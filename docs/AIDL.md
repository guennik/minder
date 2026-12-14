# Minder AIDL & IPC Developer Guide

Minder is an independent C++17 IPC driver for Linux and BSD systems, continuing the C/C++ lineage after Linux 7.4 retired `binder.c`. Even though Minder stands on its own, it speaks the exact wire protocol expected by Android 10 through Android 17 AIDL runtimes (`libbinder` and `libbinder_ndk`).

To keep Minder independent without breaking containers or tools like Waydroid and LXC, Minder creates its own `/dev/minder*` nodes and `minder` filesystem first, and exposes legacy `binder` paths purely as symlinks and aliases.

---

## 1. Device Nodes, `minderfs`, and Compatibility Symlinks

### Static Device Nodes (`/dev`)

When `minder.ko` loads, it registers Minder-native device nodes and sets up legacy symlinks automatically (through `99-minder.rules` on udev systems, `make_dev_alias` on FreeBSD and DragonFly BSD, or installer fallback symlinks):

| Primary Minder Device | Compatibility Symlink | Default Mode | Typical Use |
| --- | --- | --- | --- |
| `/dev/minder` | `/dev/binder -> minder` | `0666` | General & framework AIDL services |
| `/dev/hwminder` | `/dev/hwbinder -> hwminder` | `0666` | Hardware / HAL IPC services |
| `/dev/vndminder` | `/dev/vndbinder -> vndminder` | `0666` | Vendor-internal IPC services |

### Dynamic Filesystem (`minderfs` + `binder` Alias)

On Linux, Minder registers `minder` as its primary filesystem and `binder` as a compatibility alias:

```sh
# Recommended: mount under /dev/minderfs and symlink /dev/binderfs
sudo mkdir -p /dev/minderfs
sudo mount -t minder minder /dev/minderfs
sudo ln -sfn /dev/minderfs /dev/binderfs

# Legacy mounts (such as Waydroid or LXC) still work directly without changes:
# sudo mount -t binder binder /dev/binderfs
```

Every mounted `minderfs` instance contains primary nodes alongside VFS symlinks:

- `minder-control` + symlink `binder-control -> minder-control`
- `minder`, `hwminder`, `vndminder` + symlinks `binder -> minder`, `hwbinder -> hwminder`, `vndbinder -> vndminder`
- `minder_logs/` (when mounted with `-o stats=global`) + symlink `binder_logs -> minder_logs`
- `features/` (`oneway_spam_detection`, `extended_error`, `freeze_notification`, `transaction_report`, `transaction_update`)

You can allocate extra isolated IPC devices on demand with `MINDER_LINUX_IOCTL_CTL_ADD` on `/dev/minderfs/minder-control` (or through `binder-control`).

---

## 2. Supported Android 10–17 AIDL Features

Minder's public UAPI ([include/minder_uapi.h](../include/minder_uapi.h)) and core engine cover the protocol features used across Android 10 to Android 17:

- **Standard meta-transaction codes:**
  - `MINDER_INTERFACE_TRANSACTION` (`_NTF`) and `MINDER_PING_TRANSACTION` (`_PNG`)
  - `MINDER_DUMP_TRANSACTION` (`_DMP`) and `MINDER_SHELL_COMMAND_TRANSACTION` (`_CMD`)
  - `MINDER_SYSPROPS_TRANSACTION` (`_SPR`), `MINDER_EXTENSION_TRANSACTION` (`_EXT`), and `MINDER_DEBUG_PID_TRANSACTION` (`_PID`)
  - Method call range: `MINDER_FIRST_CALL_TRANSACTION` (`0x00000001`) through `MINDER_LAST_CALL_TRANSACTION` (`0x00ffffff`)
- **Object and scheduling flags (Android 10+):**
  - `MINDER_FLAT_BINDER_FLAG_ACCEPTS_FDS` (`0x100`)
  - `MINDER_FLAT_BINDER_FLAG_SCHED_POLICY_MASK` (`0x600`) and `MINDER_FLAT_BINDER_FLAG_INHERIT_RT` (`0x800`)
  - `MINDER_FLAT_BINDER_FLAG_TXN_SECURITY_CTX` (`0x1000`, delivers `MINDER_BR_TRANSACTION_SEC_CTX`)
- **Security, freezing, and coalescing (Android 11–17):**
  - `MINDER_TF_CLEAR_BUF` (`0x20`) — wipes sensitive parcel buffers to zero as soon as `MINDER_BC_FREE_BUFFER` runs
  - `MINDER_OP_ENABLE_ONEWAY_SPAM_DETECTION` + Netlink multicast reports
  - `MINDER_OP_GET_EXTENDED_ERROR` for detailed failure diagnostics
  - `MINDER_OP_FREEZE`, `MINDER_OP_GET_FROZEN_INFO`, and freeze notifications (`MINDER_BC_REQUEST_FREEZE_NOTIFICATION` / `MINDER_BR_FROZEN_BINDER`)
  - `MINDER_TF_ONE_WAY | MINDER_TF_UPDATE_TXN` (`0x41`) — replaces older queued oneway updates while the target process is frozen

---

## 3. Writing C++17 AIDL Services with `AidlParcel`

If you want to build lightweight C++17 services, clients, or regression tests without pulling in Android's full `libbinder` tree, [tests/aidl_parcel.hpp](../tests/aidl_parcel.hpp) provides a header-only AIDL Parcel implementation.

### How an AIDL Call Looks on the Wire

1. **Request parcel (`AidlParcel`):**
   - `write_interface_token("org.minder.IMyService")` writes the strict-mode policy, work-source UID (`-1`), `'SYST'` header, and UTF-16LE interface descriptor.
   - Arguments follow on 4-byte boundaries (`write_int32`, `write_int64`, `write_bool`, `write_string16`).
   - Object attachments (`write_strong_binder`, `write_file_descriptor`) align to 8 bytes and record their positions in the `offsets` array automatically.
2. **Reply parcel (`AidlParcel`):**
   - Starts with `write_status(AidlStatus::ok())` (or an exception like `EX_ILLEGAL_ARGUMENT` or `EX_SERVICE_SPECIFIC`).
   - Followed by any return values.

### Minimal Client & Stub Example

```cpp
#include "aidl_parcel.hpp"

using namespace minder::aidl;

constexpr const char *kDesc = "org.minder.IMinderCalculator";
constexpr uint32_t kTxnAdd = MINDER_FIRST_CALL_TRANSACTION + 0;

// Client side: pack the request
AidlParcel req;
req.write_interface_token(kDesc);
req.write_int32(19);
req.write_int32(23);

struct minder_transaction_data tr{};
req.fill_transaction(tr, /*target_handle=*/0, kTxnAdd, /*flags=*/0);
// Send `tr` with MINDER_BC_TRANSACTION via MINDER_LINUX_IOCTL_WRITE_READ...

// Server stub side: verify token, compute result, and write reply
AidlParcel reply;
if (!in_parcel.check_interface_token(kDesc)) {
    reply.write_status(AidlStatus::from_exception(EX_ILLEGAL_ARGUMENT, "bad token"));
} else {
    int32_t a = 0, b = 0;
    in_parcel.read_int32(&a);
    in_parcel.read_int32(&b);
    reply.write_status(AidlStatus::ok());
    reply.write_int32(a + b);
}
```

> **Tip — Keeping Received Callback Handles Alive:** When your service receives a `MINDER_TYPE_HANDLE` (like an AIDL callback) inside a transaction buffer and wants to call it later, send `MINDER_BC_ACQUIRE` on `fbo.handle` **before** sending `MINDER_BC_FREE_BUFFER`. Freeing the buffer drops the temporary transaction reference. Check `test_aidl_protocol_and_service()` in [tests/test_minder.cpp](../tests/test_minder.cpp) for a complete example.

---

## 4. Running Android `aidl` / `libbinder` Binaries on Minder

Programs compiled with Android's official `aidl` tool (`aidl --lang=cpp` or `aidl --lang=ndk`) do not need any code changes:

1. Load the driver: `sudo modprobe minder`.
2. Check that `/dev/minder` and `/dev/binder -> minder` (or your `/dev/minderfs` mount and `/dev/binderfs` symlink) exist.
3. Start your service manager, container, or native binary as usual.

---

## 5. Verbose Developer Testing

Minder runs its userspace test suite in verbose mode by default (`TEST_VERBOSE=1`) with a 15-second per-test watchdog. If a test ever blocks on an IPC wait, you see the exact step and elapsed time right away instead of a silent CI hang.

```sh
# Default verbose runs
make test
make test-asan
make test-clang

# Or invoke the binary directly
./tests/test_minder --verbose   # step-by-step output
./tests/test_minder --quiet     # summary lines only (or: make test TEST_VERBOSE=0)
```

When adding new tests in [tests/test_minder.cpp](../tests/test_minder.cpp), add `VERBOSE_LOG("what this step does")` before blocking reads or writes so failures are easy to trace.
