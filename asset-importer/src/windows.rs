//! Native filesystem and Steam discovery helpers for the Windows importer.

use std::ffi::{OsStr, OsString};
use std::io;
use std::os::windows::ffi::{OsStrExt, OsStringExt};
use std::path::PathBuf;
use std::ptr::null_mut;

use windows_sys::Win32::Foundation::{
    CloseHandle, ERROR_NO_MORE_FILES, ERROR_SUCCESS, HANDLE, INVALID_HANDLE_VALUE,
};
use windows_sys::Win32::System::Diagnostics::ToolHelp::{
    CreateToolhelp32Snapshot, Process32FirstW, Process32NextW, PROCESSENTRY32W, TH32CS_SNAPPROCESS,
};
use windows_sys::Win32::System::Registry::*;
use windows_sys::Win32::System::RemoteDesktop::ProcessIdToSessionId;

pub(super) fn wide(s: &OsStr) -> io::Result<Vec<u16>> {
    let mut units: Vec<_> = s.encode_wide().collect();
    if units.contains(&0) {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "NUL in Windows path",
        ));
    }
    units.push(0);
    Ok(units)
}

pub(super) fn steam_roots() -> Vec<PathBuf> {
    let mut roots = Vec::new();
    for (hive, key, value, view) in [
        (HKEY_CURRENT_USER, r"Software\Valve\Steam", "SteamPath", 0),
        (
            HKEY_LOCAL_MACHINE,
            r"Software\Valve\Steam",
            "InstallPath",
            RRF_SUBKEY_WOW6432KEY,
        ),
        (
            HKEY_LOCAL_MACHINE,
            r"Software\Valve\Steam",
            "InstallPath",
            RRF_SUBKEY_WOW6464KEY,
        ),
    ] {
        if let Some(path) = registry_path(hive, key, value, view) {
            roots.push(path);
        }
    }
    for variable in ["ProgramFiles(x86)", "ProgramFiles"] {
        if let Some(folder) = std::env::var_os(variable) {
            roots.push(PathBuf::from(folder).join("Steam"));
        }
    }
    roots
}

fn registry_path(hive: HKEY, key: &str, value: &str, view: u32) -> Option<PathBuf> {
    let key = wide(OsStr::new(key)).ok()?;
    let value = wide(OsStr::new(value)).ok()?;
    let flags = RRF_RT_REG_SZ | view;
    let mut bytes = 0;
    // Query a UTF-16 buffer size, then read the value into owned storage.
    if unsafe {
        RegGetValueW(
            hive,
            key.as_ptr(),
            value.as_ptr(),
            flags,
            null_mut(),
            null_mut(),
            &mut bytes,
        )
    } != ERROR_SUCCESS
    {
        return None;
    }
    let mut units = vec![0u16; bytes.div_ceil(2) as usize];
    if unsafe {
        RegGetValueW(
            hive,
            key.as_ptr(),
            value.as_ptr(),
            flags,
            null_mut(),
            units.as_mut_ptr().cast(),
            &mut bytes,
        )
    } != ERROR_SUCCESS
    {
        return None;
    }
    let end = units.iter().position(|&unit| unit == 0)?;
    let path = PathBuf::from(OsString::from_wide(&units[..end]));
    path.is_absolute().then_some(path)
}

pub(super) fn steam_processes() -> io::Result<Vec<u32>> {
    fn session(pid: u32) -> Option<u32> {
        let mut id = 0;
        (unsafe { ProcessIdToSessionId(pid, &mut id) } != 0).then_some(id)
    }

    struct Snapshot(HANDLE);
    impl Drop for Snapshot {
        fn drop(&mut self) {
            unsafe { CloseHandle(self.0) };
        }
    }

    let current = session(std::process::id()).ok_or_else(io::Error::last_os_error)?;
    let handle = unsafe { CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0) };
    if handle == INVALID_HANDLE_VALUE {
        return Err(io::Error::last_os_error());
    }
    let snapshot = Snapshot(handle);
    let mut entry = PROCESSENTRY32W {
        dwSize: std::mem::size_of::<PROCESSENTRY32W>() as u32,
        ..Default::default()
    };
    let mut result = Vec::new();
    let mut more = unsafe { Process32FirstW(snapshot.0, &mut entry) };
    while more != 0 {
        let end = entry
            .szExeFile
            .iter()
            .position(|&unit| unit == 0)
            .unwrap_or(entry.szExeFile.len());
        if String::from_utf16_lossy(&entry.szExeFile[..end]).eq_ignore_ascii_case("steam.exe")
            && session(entry.th32ProcessID) == Some(current)
        {
            result.push(entry.th32ProcessID);
        }
        more = unsafe { Process32NextW(snapshot.0, &mut entry) };
    }
    let error = io::Error::last_os_error();
    if error.raw_os_error() != Some(ERROR_NO_MORE_FILES as i32) {
        return Err(error);
    }
    Ok(result)
}
