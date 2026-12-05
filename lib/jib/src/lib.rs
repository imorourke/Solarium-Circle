#![no_std]

extern crate alloc;

mod circle;

use alloc::boxed::Box;
use circle::CircleAllocator;

#[global_allocator]
static GLOBAL_ALLOCATOR: CircleAllocator = CircleAllocator;

#[cfg(not(test))]
#[panic_handler]
fn panic(info: &core::panic::PanicInfo) -> ! {
    use alloc::{ffi::CString, string::ToString};
    use core::ffi::c_char;

    unsafe extern "C" {
        fn write_to_log(c: *const c_char);
    }

    if let Ok(msg) = CString::new(info.to_string()) {
        unsafe {
            write_to_log(msg.as_ptr());
        }
    }

    loop {}
}

#[derive(Default)]
pub struct Computer {
    cpu: jib_cpu::cpu::Processor,
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_new() -> *mut Computer {
    let val = Box::new(Computer::default());
    Box::into_raw(val)
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_step(ptr: *mut Computer) -> i32 {
    if let Some(comp) = unsafe { ptr.as_mut() } {
        if comp.cpu.step().is_err() {
            return -1;
        }
    }
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_destroy(ptr: *mut Computer) {
    if !ptr.is_null() {
        drop(unsafe { Box::from_raw(ptr) })
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn test_func() -> f32 {
    0.3
}
