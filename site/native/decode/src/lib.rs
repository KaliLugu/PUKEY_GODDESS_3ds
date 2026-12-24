// The decoder of converter/decode, called directly from the page (WebAssembly).
#[allow(dead_code)]
#[path = "../../../../converter/decode/src/main.rs"]
mod decode;

#[no_mangle]
pub extern "C" fn reserve(size: usize) -> *mut u8 {
    Box::into_raw(vec![0u8; size].into_boxed_slice()) as *mut u8
}

/// # Safety
/// `p` and `size` must come from `reserve`, or from the last result.
#[no_mangle]
pub unsafe extern "C" fn release(p: *mut u8, size: usize) {
    drop(Box::from_raw(std::ptr::slice_from_raw_parts_mut(p, size)));
}

static mut SIZE: usize = 0;

/// Size of the last result.
#[no_mangle]
pub extern "C" fn size() -> usize {
    unsafe { SIZE }
}

fn give(out: Vec<u8>) -> *mut u8 {
    unsafe { SIZE = out.len() };
    Box::into_raw(out.into_boxed_slice()) as *mut u8
}

/// # Safety
/// `p` must point to `size` readable bytes.
#[no_mangle]
pub unsafe extern "C" fn oodle(p: *const u8, size: usize) -> *mut u8 {
    give(decode::oodle(std::slice::from_raw_parts(p, size)))
}

/// # Safety
/// `p` must point to `size` readable bytes.
#[no_mangle]
pub unsafe extern "C" fn bc7(p: *const u8, size: usize, width: usize, height: usize) -> *mut u8 {
    give(decode::bc7(std::slice::from_raw_parts(p, size), width, height))
}
