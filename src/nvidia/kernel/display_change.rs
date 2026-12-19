//! Scoped bracketing for `NV0073_CTRL_CMD_SPECIFIC_DISPLAY_CHANGE`.
//!
//! Stock NVKMS brackets every modeset (including display disable) with a
//! START/END pair carrying the *new* display mask.  Sending the two controls
//! by hand makes it possible to forget one side or pair them with the wrong
//! mask; this module exposes only [`with_display_change`], whose
//! [`DisplayChangeContext`] is private and is only handed to the closure.  Its
//! `Drop` always sends the END control, even if the closure returns early.

use core::ffi::c_void;
use core::marker::PhantomData;

const NV_RM_OP_CONTROL: u32 = 0x36;
const NV0073_CMD_SPECIFIC_DISPLAY_CHANGE: u32 = 0x0073_02a4;

/// C ABI of `struct nv_rm_op_control_cmd` in `nvidia_rs_modeset.c`
/// (NVOS54_PARAMETERS starts at +8: client, object, cmd, flags, params, size, status).
#[repr(C)]
struct NvRmOpControlCmd {
    op: u32,
    pad: u32,
    h_client: u32,
    h_object: u32,
    cmd: u32,
    flags: u32,
    params: u64,
    params_size: u32,
    status: u32,
}

fn send_display_change(h_client: u32, h_object: u32, new_devices: u32, start: bool) -> u32 {
    if h_client == 0 {
        return 0;
    }
    let mut params = [0u8; 16];
    // NV0073_CTRL_SPECIFIC_DISPLAY_CHANGE_PARAMS:
    // +0x04 newDevices, +0x0c enable (START=1 / END=0), +0x00 subDeviceInstance=0.
    params[4..8].copy_from_slice(&new_devices.to_le_bytes());
    params[12..16].copy_from_slice(&u32::from(start).to_le_bytes());
    let mut cmd = NvRmOpControlCmd {
        op: NV_RM_OP_CONTROL,
        pad: 0,
        h_client,
        h_object,
        cmd: NV0073_CMD_SPECIFIC_DISPLAY_CHANGE,
        flags: 0,
        params: params.as_mut_ptr() as u64,
        params_size: params.len() as u32,
        status: 0xffff,
    };
    // SAFETY: cmd and params live on this stack frame for the duration of the
    // call; nv_rs_modeset_op copies through them synchronously and releases its
    // locks before returning.
    unsafe {
        crate::modeset_ffi::nv_rs_modeset_op(
            core::ptr::null_mut(),
            (&mut cmd as *mut NvRmOpControlCmd).cast(),
        );
    }
    cmd.status
}

/// Proof that a DISPLAY_CHANGE START has been issued and must be paired with
/// an END.  The fields are private and the value is only obtainable inside
/// [`with_display_change`]'s closure, so callers cannot construct one or issue
/// an unpaired display change.
pub struct DisplayChangeContext<'a> {
    h_client: u32,
    h_object: u32,
    new_devices: u32,
    _scope: PhantomData<&'a mut ()>,
}

impl DisplayChangeContext<'_> {
    /// The display mask announced by this bracket (0 for a disable modeset).
    pub fn new_devices(&self) -> u32 {
        self.new_devices
    }
}

impl Drop for DisplayChangeContext<'_> {
    fn drop(&mut self) {
        let _ = send_display_change(self.h_client, self.h_object, self.new_devices, false);
    }
}

/// Runs `body` between DISPLAY_CHANGE START and END for `new_devices`.
///
/// START and END are paired by construction: END runs from `Drop`, including
/// on an early return from `body`.
pub fn with_display_change<T>(
    h_client: u32,
    h_object: u32,
    new_devices: u32,
    body: impl FnOnce(&DisplayChangeContext<'_>) -> T,
) -> T {
    let ctx = DisplayChangeContext {
        h_client,
        h_object,
        new_devices,
        _scope: PhantomData,
    };
    if h_client != 0 {
        let _ = send_display_change(h_client, h_object, new_devices, true);
    }
    body(&ctx)
}

/// Callback type used by the C modeset bridge to enter [`with_display_change`].
pub type DisplayChangeBody = unsafe extern "C" fn(arg: *mut c_void) -> i32;

/// C ABI trampoline: `nv_rs_modeset.ko` cannot write a Rust closure, so C
/// passes the body as a callback.  The context itself is never exposed to C;
/// the only way to send DISPLAY_CHANGE is through this bracketed call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nv_rs_modeset_with_display_change(
    h_client: u32,
    h_object: u32,
    new_devices: u32,
    body: Option<DisplayChangeBody>,
    arg: *mut c_void,
) -> i32 {
    with_display_change(h_client, h_object, new_devices, |_ctx| match body {
        // SAFETY: the C bridge passes a callback and arg matching its own
        // stack lifetime; the outer call never returns before the callback.
        Some(f) => unsafe { f(arg) },
        None => 0,
    })
}
