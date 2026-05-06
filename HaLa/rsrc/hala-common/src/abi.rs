//! Read-only ABI bridge helpers for the Phase 1 native surface.

use std::ffi::CStr;

use crate::{error, ffi, HalaResult};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HandleOwnership {
    Owned,
    Borrowed,
    Shared,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct AbiInfoSnapshot {
    pub magic: u32,
    pub abi_version: u32,
    pub struct_size: u32,
    pub build_id: String,
    pub compiler: String,
    pub pointer_size: u32,
    pub alignment: u32,
}

impl AbiInfoSnapshot {
    pub fn has_valid_magic(&self) -> bool {
        self.magic == ffi::HALA_HANDLE_MAGIC
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct FfiTypeDescriptor {
    pub type_id: i32,
    pub size: u32,
    pub alignment: u32,
    pub name: String,
    pub c_type: String,
    pub rust_type: String,
    pub python_type: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HandleSnapshot {
    pub magic: u32,
    pub type_tag: u16,
    pub ownership: HandleOwnership,
    pub flags: u8,
    pub generation: u32,
    pub pointer_addr: usize,
    pub has_ref_count: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct PluginDescriptorSnapshot {
    pub plugin_name: String,
    pub plugin_version: String,
    pub abi_info: AbiInfoSnapshot,
    pub has_init: bool,
    pub has_shutdown: bool,
}

fn cstr_to_string(ptr: *const libc::c_char, field: &'static str) -> HalaResult<String> {
    if ptr.is_null() {
        return Err(error::null_pointer(field));
    }

    let text = unsafe { CStr::from_ptr(ptr) };
    Ok(text.to_string_lossy().into_owned())
}

fn decode_ownership(raw: u8) -> HalaResult<HandleOwnership> {
    match raw {
        ffi::HALA_OWN_OWNED => Ok(HandleOwnership::Owned),
        ffi::HALA_OWN_BORROWED => Ok(HandleOwnership::Borrowed),
        ffi::HALA_OWN_SHARED => Ok(HandleOwnership::Shared),
        _ => Err(error::invalid_argument("invalid handle ownership tag")
            .with_context("ownership", raw.to_string())),
    }
}

pub fn abi_info_snapshot_from_raw(raw: &ffi::hala_abi_info_t) -> HalaResult<AbiInfoSnapshot> {
    Ok(AbiInfoSnapshot {
        magic: raw.magic,
        abi_version: raw.abi_version,
        struct_size: raw.struct_size,
        build_id: cstr_to_string(raw.build_id, "hala_abi_info_t.build_id")?,
        compiler: cstr_to_string(raw.compiler, "hala_abi_info_t.compiler")?,
        pointer_size: raw.pointer_size,
        alignment: raw.alignment,
    })
}

pub fn ffi_type_descriptor_from_raw(
    raw: &ffi::hala_ffi_type_desc_t,
) -> HalaResult<FfiTypeDescriptor> {
    Ok(FfiTypeDescriptor {
        type_id: raw.type_,
        size: raw.size,
        alignment: raw.alignment,
        name: cstr_to_string(raw.name, "hala_ffi_type_desc_t.name")?,
        c_type: cstr_to_string(raw.c_type, "hala_ffi_type_desc_t.c_type")?,
        rust_type: cstr_to_string(raw.rust_type, "hala_ffi_type_desc_t.rust_type")?,
        python_type: cstr_to_string(raw.python_type, "hala_ffi_type_desc_t.python_type")?,
    })
}

pub fn handle_snapshot_from_raw(raw: &ffi::hala_handle_t) -> HalaResult<HandleSnapshot> {
    Ok(HandleSnapshot {
        magic: raw.magic,
        type_tag: raw.type_tag,
        ownership: decode_ownership(raw.ownership)?,
        flags: raw.flags,
        generation: raw.generation,
        pointer_addr: raw.ptr as usize,
        has_ref_count: !raw.ref_count.is_null(),
    })
}

pub fn plugin_descriptor_snapshot_from_raw(
    raw: &ffi::hala_plugin_desc_t,
) -> HalaResult<PluginDescriptorSnapshot> {
    let abi_info = unsafe { raw.abi_info.as_ref() }
        .ok_or_else(|| error::null_pointer("hala_plugin_desc_t.abi_info"))?;
    Ok(PluginDescriptorSnapshot {
        plugin_name: cstr_to_string(raw.plugin_name, "hala_plugin_desc_t.plugin_name")?,
        plugin_version: cstr_to_string(raw.plugin_version, "hala_plugin_desc_t.plugin_version")?,
        abi_info: abi_info_snapshot_from_raw(abi_info)?,
        has_init: raw.init.is_some(),
        has_shutdown: raw.shutdown.is_some(),
    })
}

pub fn current_abi_info_snapshot() -> HalaResult<AbiInfoSnapshot> {
    let raw = unsafe { ffi::hala_abi_info().as_ref() }
        .ok_or_else(|| error::null_pointer("hala_abi_info"))?;
    abi_info_snapshot_from_raw(raw)
}

pub fn handle_type_name(type_tag: ffi::hala_handle_type_t) -> HalaResult<String> {
    let raw = unsafe { ffi::hala_handle_type_name(type_tag) };
    cstr_to_string(raw, "hala_handle_type_name")
}

pub fn runtime_version_text() -> HalaResult<String> {
    let raw = unsafe { ffi::hala_version() };
    cstr_to_string(raw, "hala_version")
}

pub fn ffi_type_table_snapshot() -> HalaResult<Vec<FfiTypeDescriptor>> {
    let count = unsafe { ffi::hala_ffi_type_count() };
    if count < 0 {
        return Err(error::invalid_argument("negative ffi type count"));
    }

    let mut descriptors = Vec::with_capacity(count as usize);
    for index in 0..count {
        let raw = unsafe { ffi::hala_ffi_type_info(index) };
        let raw = unsafe { raw.as_ref() }.ok_or_else(|| {
            error::null_pointer("hala_ffi_type_info").with_context("index", index.to_string())
        })?;
        descriptors.push(ffi_type_descriptor_from_raw(raw)?);
    }
    Ok(descriptors)
}

#[cfg(test)]
mod tests {
    use std::ffi::CString;
    use std::ptr::NonNull;

    use super::*;

    unsafe extern "C" fn test_plugin_init() -> libc::c_int {
        0
    }

    unsafe extern "C" fn test_plugin_shutdown() {}

    #[test]
    fn abi_info_snapshot_preserves_strings_and_fields() {
        let build_id = CString::new("phase1-runtime-abi").unwrap();
        let compiler = CString::new("msvc").unwrap();
        let raw = ffi::hala_abi_info_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            abi_version: 0x0003_0000,
            struct_size: 32,
            build_id: build_id.as_ptr(),
            compiler: compiler.as_ptr(),
            pointer_size: 8,
            alignment: 64,
        };

        let snapshot = abi_info_snapshot_from_raw(&raw).unwrap();
        assert!(snapshot.has_valid_magic());
        assert_eq!(snapshot.build_id, "phase1-runtime-abi");
        assert_eq!(snapshot.compiler, "msvc");
        assert_eq!(snapshot.alignment, 64);
    }

    #[test]
    fn ffi_type_descriptor_snapshot_copies_native_strings() {
        let name = CString::new("handle").unwrap();
        let c_type = CString::new("hala_handle_t").unwrap();
        let rust_type = CString::new("HalaHandle").unwrap();
        let python_type = CString::new("HalaHandle").unwrap();
        let raw = ffi::hala_ffi_type_desc_t {
            type_: ffi::HALA_FFI_HANDLE,
            size: 32,
            alignment: 8,
            name: name.as_ptr(),
            c_type: c_type.as_ptr(),
            rust_type: rust_type.as_ptr(),
            python_type: python_type.as_ptr(),
        };

        let descriptor = ffi_type_descriptor_from_raw(&raw).unwrap();
        assert_eq!(descriptor.type_id, ffi::HALA_FFI_HANDLE);
        assert_eq!(descriptor.name, "handle");
        assert_eq!(descriptor.c_type, "hala_handle_t");
        assert_eq!(descriptor.rust_type, "HalaHandle");
    }

    #[test]
    fn handle_snapshot_decodes_ownership_and_pointer_presence() {
        let raw = ffi::hala_handle_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            type_tag: 0x0100,
            ownership: ffi::HALA_OWN_SHARED,
            flags: 3,
            generation: 7,
            reserved: 0,
            ptr: NonNull::<libc::c_void>::dangling().as_ptr(),
            ref_count: NonNull::<i32>::dangling().as_ptr(),
        };

        let snapshot = handle_snapshot_from_raw(&raw).unwrap();
        assert_eq!(snapshot.ownership, HandleOwnership::Shared);
        assert!(snapshot.has_ref_count);
        assert_ne!(snapshot.pointer_addr, 0);
    }

    #[test]
    fn plugin_descriptor_snapshot_decodes_names_and_flags() {
        let build_id = CString::new("phase1-plugin").unwrap();
        let compiler = CString::new("mingw").unwrap();
        let plugin_name = CString::new("demo.plugin").unwrap();
        let plugin_version = CString::new("0.3.0").unwrap();
        let abi = ffi::hala_abi_info_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            abi_version: 0x0003_0000,
            struct_size: 32,
            build_id: build_id.as_ptr(),
            compiler: compiler.as_ptr(),
            pointer_size: 8,
            alignment: 64,
        };
        let raw = ffi::hala_plugin_desc_t {
            abi_info: &abi,
            plugin_name: plugin_name.as_ptr(),
            plugin_version: plugin_version.as_ptr(),
            init: Some(test_plugin_init),
            shutdown: Some(test_plugin_shutdown),
        };

        let snapshot = plugin_descriptor_snapshot_from_raw(&raw).unwrap();
        assert_eq!(snapshot.plugin_name, "demo.plugin");
        assert_eq!(snapshot.plugin_version, "0.3.0");
        assert!(snapshot.has_init);
        assert!(snapshot.has_shutdown);
        assert!(snapshot.abi_info.has_valid_magic());
    }
}
