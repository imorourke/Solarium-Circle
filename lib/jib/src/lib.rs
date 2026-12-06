#![no_std]

extern crate alloc;

mod circle;
mod rtc_timer_dev;

use alloc::{boxed::Box, rc::Rc, vec, vec::Vec};
use circle::CircleAllocator;
use core::{cell::RefCell, slice};
use jib_computer_defs::{
    BOOTLOADER_START_ADDR, ComputerPram, DEVICE_HD_START_ADDR, DEVICE_START_ADDR, INIT_RO_LEN,
    MEMORY_SIZE,
};
use jib_cpu::{
    device::{
        BlockDevice, DEVICE_MEM_SIZE, InterruptClockDevice, ProcessorDevice,
        SerialInputOutputDevice,
    },
    memory::{ReadOnlySegment, ReadWriteSegment},
};

use crate::rtc_timer_dev::RtcTimerDevice;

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

pub struct Computer {
    cpu: jib_cpu::cpu::Processor,
    serial_io: Rc<RefCell<jib_cpu::device::SerialInputOutputDevice>>,
    os_image: Rc<RefCell<jib_cpu::device::BlockDevice>>,
}

impl Computer {
    pub fn new(data: &[u8], bootloader: &[u8]) -> Self {
        let mut cpu = jib_cpu::cpu::Processor::default();

        let mut reset_vec_data: Vec<u8> = vec![0; INIT_RO_LEN as usize];

        let start_loc = BOOTLOADER_START_ADDR;

        for (i, x) in start_loc.to_be_bytes().iter().enumerate() {
            reset_vec_data[i] = *x;
            reset_vec_data[i + core::mem::size_of::<u32>()] = *x;
        }

        assert!(reset_vec_data.len() == INIT_RO_LEN as usize);

        cpu.memory_add_segment(
            0,
            Rc::new(RefCell::new(ReadOnlySegment::new(reset_vec_data))),
        )
        .expect("unable to allocate R/O memory");

        cpu.memory_add_segment(
            INIT_RO_LEN,
            Rc::new(RefCell::new(ReadWriteSegment::new(
                (MEMORY_SIZE - INIT_RO_LEN) as usize,
            ))),
        )
        .expect("unable to allocate R/W memory");

        assert!(bootloader.len() <= (DEVICE_START_ADDR - BOOTLOADER_START_ADDR) as usize);

        // Create common handles
        let serial_io = Rc::new(RefCell::new(SerialInputOutputDevice::new(512)));
        let os_image = Rc::new(RefCell::new(BlockDevice::from_slice(data)));

        // Create processor devices
        let proc_devs: [Rc<RefCell<dyn ProcessorDevice>>; 4] = [
            serial_io.clone(),
            Rc::new(RefCell::new(ComputerPram::default())),
            Rc::new(RefCell::new(InterruptClockDevice::default())),
            Rc::new(RefCell::new(RtcTimerDevice::default())),
        ];

        for (i, v) in proc_devs.iter().enumerate() {
            cpu.memory_add_segment(DEVICE_START_ADDR + DEVICE_MEM_SIZE * i as u32, v.clone())
                .expect("unable to add standard device memory");
            cpu.device_add(v.clone())
                .expect("unable to add standard device");
        }

        // Setup block device
        cpu.memory_add_segment(DEVICE_HD_START_ADDR, os_image.clone())
            .expect("unable to add HD memory");
        cpu.device_add(os_image.clone())
            .expect("unable to add HD device");

        // Include bootloader
        cpu.memory_add_segment(
            BOOTLOADER_START_ADDR,
            Rc::new(RefCell::new(ReadOnlySegment::new(bootloader.to_vec()))),
        )
        .expect("unable to add bootloader");

        cpu.reset(jib_cpu::cpu::ResetType::Hard)
            .expect("unable to reset CPU");

        Self {
            cpu,
            serial_io,
            os_image,
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_new(
    data: *const u8,
    data_len: usize,
    bootloader: *const u8,
    bootloader_len: usize,
) -> *mut Computer {
    if !data.is_null() {
        let val = Box::new(Computer::new(
            unsafe { slice::from_raw_parts(data, data_len) },
            unsafe { slice::from_raw_parts(bootloader, bootloader_len) },
        ));
        Box::into_raw(val)
    } else {
        core::ptr::null_mut()
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_current_pos(ptr: *const Computer) -> u32 {
    if let Some(comp) = unsafe { ptr.as_ref() } {
        comp.cpu.get_current_pc().unwrap_or(0)
    } else {
        0
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_step(ptr: *mut Computer) -> i32 {
    if let Some(comp) = unsafe { ptr.as_mut() } {
        if comp.cpu.step().is_ok() { 0 } else { -1 }
    } else {
        -1
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_step_many(ptr: *mut Computer, count: u32) -> i32 {
    if let Some(comp) = unsafe { ptr.as_mut() } {
        for _ in 0..count {
            if comp.cpu.step().is_err() {
                return -1;
            }
        }
        0
    } else {
        -1
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_serial_put(ptr: *mut Computer, val: u8) -> i32 {
    if let Some(comp) = unsafe { ptr.as_mut() } {
        if comp.serial_io.borrow_mut().push_input(val) {
            0
        } else {
            -1
        }
    } else {
        -1
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_serial_get(ptr: *mut Computer, val: *mut u8) -> i32 {
    if let Some(comp) = unsafe { ptr.as_mut() }
        && let Some(val) = unsafe { val.as_mut() }
    {
        if let Some(v) = comp.serial_io.borrow_mut().pop_output() {
            *val = v;
            1
        } else {
            0
        }
    } else {
        -1
    }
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
