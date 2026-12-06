use core::{
    alloc::{GlobalAlloc, Layout},
    ffi::c_void,
};

struct EmbedAllocator;

unsafe extern "C" {
    fn malloc(size: usize) -> *mut c_void;
    fn free(ptr: *mut c_void);
}

unsafe impl GlobalAlloc for EmbedAllocator {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        unsafe { malloc(layout.size()) as *mut u8 }
    }

    unsafe fn dealloc(&self, ptr: *mut u8, _layout: Layout) {
        unsafe { free(ptr as *mut c_void) }
    }
}

#[global_allocator]
static GLOBAL_ALLOCATOR: EmbedAllocator = EmbedAllocator;
