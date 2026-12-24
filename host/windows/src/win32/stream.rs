//! Read only the file selected by the user. Neither the Windows decoder
//! nor a cloned cursor needs the filename.
use std::{
    ffi::c_void,
    fs::File,
    io,
    os::windows::io::{AsRawHandle, FromRawHandle, OwnedHandle},
    path::Path,
    ptr::{null, null_mut},
    sync::{Arc, Mutex, Weak},
};
use windows::{
    core::{implement, Ref, Result, HRESULT},
    Win32::{Foundation::*, System::Com::*},
};
use windows_sys::Win32::{
    Foundation::GetLastError,
    Storage::FileSystem::*,
    System::{Threading::CreateEventW, IO::*},
};

/// A local read grant. Other processes may rename or replace the file,
/// but cannot open it for writing while the grant is held.
#[derive(Clone)]
pub struct LocalTrack {
    file: Arc<File>,
    size: u64,
    pub(crate) mime: &'static str,
}

impl LocalTrack {
    pub fn open(path: &Path, mime: &'static str) -> io::Result<Self> {
        let file = exact_fs::documents::open_local_stream(path)?;
        let size = file.metadata()?.len();
        Ok(Self {
            file: Arc::new(file),
            size,
            mime,
        })
    }

    pub fn size(&self) -> u64 {
        self.size
    }

    pub(crate) fn stream(&self, lease: Weak<()>) -> IStream {
        Cursor {
            track: self.clone(),
            lease,
            position: Mutex::new(0),
        }
        .into()
    }
}

#[implement(IStream)]
struct Cursor {
    track: LocalTrack,
    lease: Weak<()>,
    position: Mutex<u64>,
}

impl Cursor {
    // SAFETY: the caller owns a writable output range of count bytes.
    unsafe fn chunk(&self, at: u64, out: *mut u8, count: u32) -> HRESULT {
        if self.lease.strong_count() == 0 {
            return STG_E_REVERTED;
        }
        let handle = self.track.file.as_raw_handle();
        let event = CreateEventW(null(), 1, 0, null());
        if event.is_null() {
            return STG_E_READFAULT;
        }
        let _event = OwnedHandle::from_raw_handle(event);
        let mut op = OVERLAPPED {
            hEvent: event,
            ..Default::default()
        };
        op.Anonymous.Anonymous.Offset = at as u32;
        op.Anonymous.Anonymous.OffsetHigh = (at >> 32) as u32;
        let mut n = 0;
        if ReadFile(handle, out, count, null_mut(), &mut op) == 0
            && GetLastError() != ERROR_IO_PENDING.0
        {
            return STG_E_READFAULT;
        }
        // The event, output and OVERLAPPED must outlive even a cancelled read.
        while GetOverlappedResultEx(handle, &op, &mut n, 50, 0) == 0 {
            if GetLastError() != WAIT_TIMEOUT.0 {
                return STG_E_READFAULT;
            }
            if self.lease.strong_count() == 0 {
                CancelIoEx(handle, &op);
                GetOverlappedResult(handle, &op, &mut n, 1);
                return STG_E_REVERTED;
            }
        }
        if n == count {
            S_OK
        } else {
            STG_E_READFAULT
        }
    }
}

impl ISequentialStream_Impl for Cursor_Impl {
    fn Read(&self, out: *mut c_void, count: u32, read: *mut u32) -> HRESULT {
        if !read.is_null() {
            unsafe { read.write(0) };
        }
        if out.is_null() && count != 0 {
            return STG_E_INVALIDPOINTER;
        }
        let mut at = self.position.lock().unwrap();
        let wanted = self.track.size.saturating_sub(*at).min(count as u64) as u32;
        let mut done = 0;
        while done < wanted {
            let n = (wanted - done).min(128 * 1024);
            // SAFETY: ISequentialStream supplies count writable bytes for this call.
            let hr = unsafe { self.chunk(*at, out.cast::<u8>().add(done as usize), n) };
            if hr != S_OK {
                return hr;
            }
            *at += n as u64;
            done += n;
            if !read.is_null() {
                unsafe { read.write(done) };
            }
        }
        if done == count {
            S_OK
        } else {
            S_FALSE
        }
    }

    fn Write(&self, _: *const c_void, _: u32, written: *mut u32) -> HRESULT {
        if !written.is_null() {
            unsafe { written.write(0) };
        }
        STG_E_ACCESSDENIED
    }
}

impl IStream_Impl for Cursor_Impl {
    fn Seek(&self, delta: i64, origin: STREAM_SEEK, result: *mut u64) -> Result<()> {
        let mut at = self.position.lock().unwrap();
        *at = match origin {
            STREAM_SEEK_SET => Some(delta as u64),
            STREAM_SEEK_CUR => at.checked_add_signed(delta),
            STREAM_SEEK_END => self.track.size.checked_add_signed(delta),
            _ => None,
        }
        .ok_or(STG_E_INVALIDFUNCTION)?;
        if !result.is_null() {
            unsafe { result.write(*at) };
        }
        Ok(())
    }

    fn Clone(&self) -> Result<IStream> {
        Ok(Cursor {
            track: self.track.clone(),
            lease: self.lease.clone(),
            position: Mutex::new(*self.position.lock().unwrap()),
        }
        .into())
    }

    fn Stat(&self, out: *mut STATSTG, _: &STATFLAG) -> Result<()> {
        if out.is_null() {
            return Err(STG_E_INVALIDPOINTER.into());
        }
        let stat = STATSTG {
            r#type: STGTY_STREAM.0 as u32,
            cbSize: self.track.size,
            grfMode: STGM_READ,
            ..Default::default()
        };
        unsafe { out.write(stat) };
        Ok(())
    }

    fn SetSize(&self, _: u64) -> Result<()> {
        Err(STG_E_ACCESSDENIED.into())
    }
    fn CopyTo(&self, _: Ref<IStream>, _: u64, _: *mut u64, _: *mut u64) -> Result<()> {
        Err(E_NOTIMPL.into())
    }
    fn Commit(&self, _: &STGC) -> Result<()> {
        Err(STG_E_ACCESSDENIED.into())
    }
    fn Revert(&self) -> Result<()> {
        Err(STG_E_INVALIDFUNCTION.into())
    }
    fn LockRegion(&self, _: u64, _: u64, _: &LOCKTYPE) -> Result<()> {
        Err(STG_E_INVALIDFUNCTION.into())
    }
    fn UnlockRegion(&self, _: u64, _: u64, _: u32) -> Result<()> {
        Err(STG_E_INVALIDFUNCTION.into())
    }
}
