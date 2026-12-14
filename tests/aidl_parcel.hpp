/* SPDX-License-Identifier: (GPL-2.0-only OR BSD-3-Clause) */
/*
 * Minder Binder IPC - Android 10-17 AIDL Wire-Format Parcel, Stub & Proxy
 *
 * Implements standard libbinder / libbinder_ndk AIDL Parcel encoding:
 *   - 4-byte aligned scalar serialization (int32, int64, bool)
 *   - UTF-16LE String16 with length prefix, NUL terminator, and 4-byte padding
 *   - Android 10-17 InterfaceToken (strict-mode policy, work-source UID, 'SYST' header, descriptor)
 *   - AIDL Status header (EX_NONE, EX_ILLEGAL_ARGUMENT, EX_SERVICE_SPECIFIC, etc.)
 *   - Embedded binder & FD objects (BINDER_TYPE_BINDER, BINDER_TYPE_HANDLE, BINDER_TYPE_FD)
 *     with accompanying binder_size_t offset table
 *   - Reference AIDL service (android.minder.IMinderCalculator) & callback
 *     (android.minder.IMinderCalcCallback)
 */

#ifndef _MINDER_TESTS_AIDL_PARCEL_HPP_
#define _MINDER_TESTS_AIDL_PARCEL_HPP_

#include "minder_uapi.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace minder {
namespace aidl {

constexpr uint32_t kInterfaceHeaderSyst = MINDER_B_PACK_CHARS('S', 'Y', 'S', 'T');
constexpr int32_t kUnsetWorkSource = -1;

enum AidlException : int32_t {
	EX_NONE = 0,
	EX_SECURITY = -1,
	EX_BAD_PARCELABLE = -2,
	EX_ILLEGAL_ARGUMENT = -3,
	EX_NULL_POINTER = -4,
	EX_ILLEGAL_STATE = -5,
	EX_SERVICE_SPECIFIC = -8,
	EX_TRANSACTION_FAILED = -129,
};

struct AidlStatus {
	int32_t code = EX_NONE;
	std::string message;
	int32_t service_specific_code = 0;

	bool is_ok() const { return code == EX_NONE; }

	static AidlStatus ok() { return AidlStatus{}; }

	static AidlStatus from_exception(int32_t ex, const std::string &msg = "")
	{
		AidlStatus s;
		s.code = ex;
		s.message = msg;
		return s;
	}

	static AidlStatus from_service_specific(int32_t err,
						const std::string &msg = "")
	{
		AidlStatus s;
		s.code = EX_SERVICE_SPECIFIC;
		s.message = msg;
		s.service_specific_code = err;
		return s;
	}
};

class AidlParcel {
public:
	AidlParcel() = default;

	AidlParcel(const uint8_t *buf, size_t len)
		: data_(buf, buf + len), read_pos_(0) {}

	static AidlParcel from_transaction(const struct minder_transaction_data &tr)
	{
		AidlParcel p;
		if (tr.data_size > 0 && tr.data.ptr.buffer != 0) {
			const auto *base = reinterpret_cast<const uint8_t *>(
				static_cast<uintptr_t>(tr.data.ptr.buffer));
			p.data_.assign(base, base + tr.data_size);
		}
		if (tr.offsets_size > 0 && tr.data.ptr.offsets != 0) {
			size_t count = tr.offsets_size / sizeof(minder_size_t);
			const auto *offs = reinterpret_cast<const minder_size_t *>(
				static_cast<uintptr_t>(tr.data.ptr.offsets));
			p.offsets_.assign(offs, offs + count);
		}
		return p;
	}

	const uint8_t *data() const { return data_.empty() ? nullptr : data_.data(); }
	size_t data_size() const { return data_.size(); }

	const minder_size_t *offsets() const
	{
		return offsets_.empty() ? nullptr : offsets_.data();
	}
	size_t offsets_size() const { return offsets_.size() * sizeof(minder_size_t); }
	size_t read_pos() const { return read_pos_; }
	void set_read_pos(size_t pos) { read_pos_ = pos; }

	void write_int32(int32_t v)
	{
		append_raw(&v, sizeof(v));
	}

	bool read_int32(int32_t *out) const
	{
		return read_raw(out, sizeof(*out));
	}

	void write_uint32(uint32_t v)
	{
		append_raw(&v, sizeof(v));
	}

	bool read_uint32(uint32_t *out) const
	{
		return read_raw(out, sizeof(*out));
	}

	void write_int64(int64_t v)
	{
		append_raw(&v, sizeof(v));
	}

	bool read_int64(int64_t *out) const
	{
		return read_raw(out, sizeof(*out));
	}

	void write_bool(bool v)
	{
		write_int32(v ? 1 : 0);
	}

	bool read_bool(bool *out) const
	{
		int32_t v = 0;
		if (!read_int32(&v))
			return false;
		*out = (v != 0);
		return true;
	}

	void write_string16(const std::string &s)
	{
		int32_t len = static_cast<int32_t>(s.size());
		write_int32(len);
		for (char c : s) {
			uint16_t u16 = static_cast<uint8_t>(c);
			append_unaligned(&u16, sizeof(u16));
		}
		uint16_t nul = 0;
		append_unaligned(&nul, sizeof(nul));
		pad_to_4();
	}

	bool read_string16(std::string *out) const
	{
		int32_t len = 0;
		if (!read_int32(&len) || len < 0)
			return false;
		size_t u16_bytes = (static_cast<size_t>(len) + 1U) * sizeof(uint16_t);
		size_t padded = align4(u16_bytes);
		if (read_pos_ + padded > data_.size())
			return false;
		out->clear();
		out->reserve(static_cast<size_t>(len));
		for (int32_t i = 0; i < len; ++i) {
			uint16_t u16 = 0;
			std::memcpy(&u16, data_.data() + read_pos_ + i * 2, sizeof(u16));
			out->push_back(static_cast<char>(u16 & 0xffU));
		}
		read_pos_ += padded;
		return true;
	}

	/*
	 * Android 10-17 libbinder Parcel::writeInterfaceToken wire layout:
	 *   [int32 strict_mode_policy]
	 *   [int32 work_source_uid]
	 *   [uint32 'SYST' header]
	 *   [String16 interface_descriptor]
	 */
	void write_interface_token(const std::string &descriptor,
				   int32_t strict_mode_policy = 0,
				   int32_t work_source_uid = kUnsetWorkSource)
	{
		write_int32(strict_mode_policy);
		write_int32(work_source_uid);
		write_uint32(kInterfaceHeaderSyst);
		write_string16(descriptor);
	}

	bool check_interface_token(const std::string &expected,
				   int32_t *out_strict_mode = nullptr,
				   int32_t *out_work_source = nullptr) const
	{
		int32_t strict_mode = 0;
		int32_t work_source = 0;
		uint32_t header = 0;
		std::string desc;
		if (!read_int32(&strict_mode) ||
		    !read_int32(&work_source) ||
		    !read_uint32(&header) ||
		    header != kInterfaceHeaderSyst ||
		    !read_string16(&desc))
			return false;
		if (out_strict_mode)
			*out_strict_mode = strict_mode;
		if (out_work_source)
			*out_work_source = work_source;
		return desc == expected;
	}

	void write_status(const AidlStatus &st)
	{
		write_int32(st.code);
		if (st.code != EX_NONE) {
			write_string16(st.message);
			if (st.code == EX_SERVICE_SPECIFIC)
				write_int32(st.service_specific_code);
		}
	}

	bool read_status(AidlStatus *out) const
	{
		AidlStatus st;
		if (!read_int32(&st.code))
			return false;
		if (st.code != EX_NONE) {
			if (!read_string16(&st.message))
				return false;
			if (st.code == EX_SERVICE_SPECIFIC &&
			    !read_int32(&st.service_specific_code))
				return false;
		}
		*out = st;
		return true;
	}

	void write_strong_binder(uint64_t binder_ptr, uint64_t cookie,
				 uint32_t flags = MINDER_FLAT_BINDER_FLAG_ACCEPTS_FDS |
						  MINDER_FLAT_BINDER_FLAG_INHERIT_RT)
	{
		pad_to_8();
		minder_size_t off = static_cast<minder_size_t>(data_.size());
		struct minder_flat_binder_object fbo{};
		fbo.hdr.type = MINDER_TYPE_BINDER;
		fbo.flags = flags;
		fbo.binder = static_cast<minder_uintptr_t>(binder_ptr);
		fbo.cookie = static_cast<minder_uintptr_t>(cookie);
		append_raw(&fbo, sizeof(fbo));
		offsets_.push_back(off);
	}

	bool read_strong_binder(struct minder_flat_binder_object *out) const
	{
		read_pos_ = align8(read_pos_);
		if (!read_raw(out, sizeof(*out)))
			return false;
		return out->hdr.type == MINDER_TYPE_BINDER ||
		       out->hdr.type == MINDER_TYPE_HANDLE;
	}

	void write_file_descriptor(uint32_t fd)
	{
		pad_to_8();
		minder_size_t off = static_cast<minder_size_t>(data_.size());
		struct minder_fd_object fdo{};
		fdo.hdr.type = MINDER_TYPE_FD;
		fdo.fd = fd;
		append_raw(&fdo, sizeof(fdo));
		offsets_.push_back(off);
	}

	bool read_file_descriptor(uint32_t *out_fd) const
	{
		read_pos_ = align8(read_pos_);
		struct minder_fd_object fdo{};
		if (!read_raw(&fdo, sizeof(fdo)))
			return false;
		if (fdo.hdr.type != MINDER_TYPE_FD)
			return false;
		*out_fd = fdo.fd;
		return true;
	}

	void fill_transaction(struct minder_transaction_data &tr,
			      uint32_t target_handle,
			      uint32_t code,
			      uint32_t flags) const
	{
		std::memset(&tr, 0, sizeof(tr));
		tr.target.handle = target_handle;
		tr.code = code;
		tr.flags = flags;
		tr.data_size = static_cast<minder_size_t>(data_size());
		tr.offsets_size = static_cast<minder_size_t>(offsets_size());
		tr.data.ptr.buffer = reinterpret_cast<minder_uintptr_t>(data());
		tr.data.ptr.offsets = reinterpret_cast<minder_uintptr_t>(offsets());
	}

private:
	static size_t align4(size_t n) { return (n + 3U) & ~size_t(3U); }
	static size_t align8(size_t n) { return (n + 7U) & ~size_t(7U); }

	void pad_to_4()
	{
		size_t target = align4(data_.size());
		if (target > data_.size())
			data_.resize(target, 0);
	}

	void pad_to_8()
	{
		size_t target = align8(data_.size());
		if (target > data_.size())
			data_.resize(target, 0);
	}

	void append_unaligned(const void *src, size_t n)
	{
		const auto *b = static_cast<const uint8_t *>(src);
		data_.insert(data_.end(), b, b + n);
	}

	void append_raw(const void *src, size_t n)
	{
		append_unaligned(src, n);
		pad_to_4();
	}

	bool read_raw(void *dst, size_t n) const
	{
		size_t padded = align4(n);
		if (read_pos_ + padded > data_.size())
			return false;
		std::memcpy(dst, data_.data() + read_pos_, n);
		read_pos_ += padded;
		return true;
	}

	std::vector<uint8_t> data_;
	std::vector<minder_size_t> offsets_;
	mutable size_t read_pos_ = 0;
};

/* -------------------------------------------------------------------------
 * Example AIDL Service: android.minder.IMinderCalculator
 * Example AIDL Callback: android.minder.IMinderCalcCallback
 * ------------------------------------------------------------------------- */
constexpr const char *kCalcDescriptor = "android.minder.IMinderCalculator";
constexpr const char *kCalcCallbackDescriptor = "android.minder.IMinderCalcCallback";

enum CalcTransaction : uint32_t {
	CALC_TXN_ADD = MINDER_FIRST_CALL_TRANSACTION + 0,
	CALC_TXN_ECHO_STRING = MINDER_FIRST_CALL_TRANSACTION + 1,
	CALC_TXN_REGISTER_CALLBACK = MINDER_FIRST_CALL_TRANSACTION + 2,
	CALC_TXN_DUP_FD_CHECK = MINDER_FIRST_CALL_TRANSACTION + 3,
	CALC_TXN_CLEAR_BUF_SECRET = MINDER_FIRST_CALL_TRANSACTION + 4,
	CALC_TXN_UPDATE_STATE = MINDER_FIRST_CALL_TRANSACTION + 5,
};

enum CalcCallbackTransaction : uint32_t {
	CALC_CB_TXN_ON_RESULT = MINDER_FIRST_CALL_TRANSACTION + 0,
};

struct CalculatorStubState {
	bool has_callback = false;
	uint32_t callback_handle = 0;
	uint32_t last_received_fd = 0;
	int32_t last_state_seq = -1;
	int32_t state_update_count = 0;

	void on_transact(uint32_t code, const AidlParcel &data,
			 AidlParcel &reply)
	{
		if (code == MINDER_INTERFACE_TRANSACTION) {
			reply.write_string16(kCalcDescriptor);
			return;
		}
		if (code == MINDER_PING_TRANSACTION) {
			return;
		}

		if (!data.check_interface_token(kCalcDescriptor)) {
			reply.write_status(AidlStatus::from_exception(
				EX_ILLEGAL_ARGUMENT, "bad interface token"));
			return;
		}

		switch (code) {
		case CALC_TXN_ADD: {
			int32_t a = 0, b = 0;
			if (!data.read_int32(&a) || !data.read_int32(&b)) {
				reply.write_status(AidlStatus::from_exception(
					EX_ILLEGAL_ARGUMENT, "missing args"));
				return;
			}
			reply.write_status(AidlStatus::ok());
			reply.write_int32(a + b);
			return;
		}
		case CALC_TXN_ECHO_STRING: {
			std::string msg;
			if (!data.read_string16(&msg)) {
				reply.write_status(AidlStatus::from_exception(
					EX_ILLEGAL_ARGUMENT, "bad string16"));
				return;
			}
			reply.write_status(AidlStatus::ok());
			reply.write_string16("echo:" + msg);
			return;
		}
		case CALC_TXN_REGISTER_CALLBACK: {
			struct minder_flat_binder_object fbo{};
			if (!data.read_strong_binder(&fbo) ||
			    fbo.hdr.type != MINDER_TYPE_HANDLE) {
				reply.write_status(AidlStatus::from_exception(
					EX_ILLEGAL_ARGUMENT, "expected binder handle"));
				return;
			}
			has_callback = true;
			callback_handle = fbo.handle;
			reply.write_status(AidlStatus::ok());
			return;
		}
		case CALC_TXN_DUP_FD_CHECK: {
			uint32_t fd = 0;
			if (!data.read_file_descriptor(&fd)) {
				reply.write_status(AidlStatus::from_exception(
					EX_ILLEGAL_ARGUMENT, "expected fd"));
				return;
			}
			last_received_fd = fd;
			reply.write_status(AidlStatus::ok());
			reply.write_int32(static_cast<int32_t>(fd));
			return;
		}
		case CALC_TXN_CLEAR_BUF_SECRET: {
			std::string secret;
			if (!data.read_string16(&secret)) {
				reply.write_status(AidlStatus::from_exception(
					EX_ILLEGAL_ARGUMENT, "bad secret"));
				return;
			}
			reply.write_status(AidlStatus::ok());
			reply.write_int32(static_cast<int32_t>(secret.size()));
			return;
		}
		case CALC_TXN_UPDATE_STATE: {
			int32_t seq = 0;
			if (data.read_int32(&seq)) {
				last_state_seq = seq;
				++state_update_count;
			}
			return;
		}
		default:
			reply.write_status(AidlStatus::from_exception(
				EX_ILLEGAL_ARGUMENT, "unknown txn code"));
			return;
		}
	}
};

} /* namespace aidl */
} /* namespace minder */

#endif /* _MINDER_TESTS_AIDL_PARCEL_HPP_ */
