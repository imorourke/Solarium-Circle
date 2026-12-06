#![no_std]

extern crate alloc;

/// cbindgen:ignore
mod embed;

mod rtc_clock_dev;
mod rtc_timer_dev;

use alloc::{boxed::Box, rc::Rc, vec, vec::Vec};
use core::{cell::RefCell, slice, time::Duration};
use jib_computer_defs::{
    BOOTLOADER_START_ADDR, ComputerPram, DEVICE_HD_START_ADDR, DEVICE_START_ADDR, INIT_RO_LEN,
    MEMORY_RW_SIZE, MEMORY_TOP,
};
use jib_cpu::{
    device::{
        BlankDevice, BlockDevice, DEVICE_MEM_SIZE, InterruptClockDevice, ProcessorDevice,
        SerialInputOutputDevice,
    },
    memory::{ReadOnlySegment, ReadWriteSegment},
};

use crate::{rtc_clock_dev::RtcClockDevice, rtc_timer_dev::RtcTimerDevice};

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

#[repr(C)]
#[derive(Default, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub struct ComputerTimestamp {
    year: u32,
    month: u32,
    day0: u32,
    hour: u32,
    minute: u32,
    second: u32,
    timestamp_millis: u32,
}

unsafe extern "C" {
    fn clear_screen();
    fn get_micros() -> u64;
    fn get_timestamp() -> ComputerTimestamp;
}

fn current_time() -> Duration {
    Duration::from_micros(unsafe { get_micros() })
}

pub struct Computer {
    cpu: jib_cpu::cpu::Processor,
    serial_io: Rc<RefCell<jib_cpu::device::SerialInputOutputDevice>>,
    //os_image: Rc<RefCell<jib_cpu::device::BlockDevice>>,
}

impl Computer {
    pub fn new(data: &[u8], bootloader: &[u8]) -> Self {
        let mut cpu = jib_cpu::cpu::Processor::default();

        // Define the initial starting locations for the reset vectors
        let mut reset_vec_data: Vec<u8> = vec![0; INIT_RO_LEN as usize];
        for (i, x) in BOOTLOADER_START_ADDR.to_be_bytes().iter().enumerate() {
            reset_vec_data[i] = *x;
            reset_vec_data[i + core::mem::size_of::<u32>()] = *x;
        }
        assert!(reset_vec_data.len() == INIT_RO_LEN as usize);

        cpu.memory_add_segment(
            0,
            Rc::new(RefCell::new(ReadOnlySegment::new(reset_vec_data))),
        )
        .expect("unable to allocate R/O memory");

        assert!(MEMORY_TOP > INIT_RO_LEN);

        cpu.memory_add_segment(
            INIT_RO_LEN,
            Rc::new(RefCell::new(ReadWriteSegment::new(MEMORY_RW_SIZE as usize))),
        )
        .expect("unable to allocate R/W memory");

        assert!(bootloader.len() <= (DEVICE_START_ADDR - BOOTLOADER_START_ADDR) as usize);

        // Create common handles
        let serial_io = Rc::new(RefCell::new(SerialInputOutputDevice::new(512)));
        serial_io
            .borrow_mut()
            .set_clear_func(Some(Box::new(|| unsafe { clear_screen() })));
        let os_image = Rc::new(RefCell::new(BlockDevice::from_slice(data)));

        // Create processor devices
        let blank_dev = Rc::new(RefCell::new(BlankDevice));
        let proc_devs: [Rc<RefCell<dyn ProcessorDevice>>; 5] = [
            serial_io.clone(),
            Rc::new(RefCell::new(ComputerPram::default())),
            Rc::new(RefCell::new(InterruptClockDevice::default())),
            Rc::new(RefCell::new(RtcTimerDevice::default())),
            Rc::new(RefCell::new(RtcClockDevice::default())),
        ];

        for i in 0..jib_computer_defs::DEVICE_COUNT {
            let dev_loc = jib_computer_defs::DEVICE_START_ADDR + (i as u32) * DEVICE_MEM_SIZE;

            let dev = if let Some(d) = proc_devs.get(i) {
                cpu.device_add(d.clone())
                    .expect("unable to add standard device");
                d.clone()
            } else {
                blank_dev.clone()
            };

            cpu.memory_add_segment(dev_loc, dev)
                .expect("unable to add standard device memory");
        }

        // Setup block device
        cpu.memory_add_segment(DEVICE_HD_START_ADDR, os_image.clone())
            .expect("unable to add HD memory");
        cpu.device_add(os_image.clone())
            .expect("unable to add HD device");

        // Include bootloader
        cpu.memory_add_segment(
            BOOTLOADER_START_ADDR,
            Rc::new(RefCell::new(ReadWriteSegment::new_reset(
                bootloader.len(),
                bootloader.into(),
            ))),
        )
        .expect("unable to add bootloader");

        cpu.reset(jib_cpu::cpu::ResetType::Hard)
            .expect("unable to reset CPU");

        Self {
            cpu,
            serial_io,
            //os_image,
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
        match comp.cpu.step_no_catch() {
            Ok(()) => 0,
            Err(e) => panic!("{e}"),
        }
    } else {
        -1
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn jib_step_many(ptr: *mut Computer, count: u32) -> i32 {
    if let Some(comp) = unsafe { ptr.as_mut() } {
        for _ in 0..count {
            if comp.cpu.step_no_catch().is_err() {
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
