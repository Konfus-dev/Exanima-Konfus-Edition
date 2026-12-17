/* emf.h - a stand-in for the part of the Exanima Modding Toolkit's framework
 * (emf.dll) that Cruor 1.0.1 uses. The 11 functions keep EMTK's exact ABI
 * (see Source/docs/reference/emtk-api). They never change the game themselves:
 * every hook and patch goes to the backend the host mod sets, which uses Hearth. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* safer_ffi repr_c::Vec<u8> / repr_c::String */
typedef struct { uint8_t *ptr; size_t len; size_t cap; } EmfVec;
/* GetSettingReturnValue<bool> */
typedef struct { bool value; bool found; } EmfSettingBool;

typedef struct EmfHook EmfHook;
typedef struct EmfPatch EmfPatch;

typedef struct EmfBackend {
    uint8_t *imageBase;              /* Exanima.exe in memory */
    size_t   imageSize;
    void  *(*alloc)(size_t);         /* memory Cruor may free (Rust's allocator: HeapAlloc on the process heap) */
    int    (*hookInstall)(const char *name, void *target, void *replacement, void **original);
    int    (*hookRemove)(const char *name, void *target);
    int    (*patchApply)(uint8_t *at, const uint8_t *bytes, size_t len, uint8_t *saved);
    int    (*patchRevert)(uint8_t *at, const uint8_t *saved, size_t len);
    int    (*settingBool)(const char *key, int *found);   /* returns the value */
    void   (*log)(const char *line);
} EmfBackend;   /* every int-returning function: 0 = ok */

void emf_set_backend(const EmfBackend *b);
void *emf_scan(const uint8_t *base, size_t size, const char *sig, size_t sigLen);

/* EMTK framework ABI (ordinals in emf.def) */
void           *scan_memory(EmfVec signature);
EmfVec          read_bytes(const void *pointer, size_t length);
EmfPatch       *patch_new(uint64_t address, EmfVec data);
bool            patch_apply(EmfPatch *patch);
bool            patch_revert(EmfPatch *patch);
bool            patch_is_applied(const EmfPatch *patch);
EmfHook        *hook_new(EmfVec hookName, void **targetFnPtr, void *replacementFnPtr);
bool            hook_apply(EmfHook *hook);
bool            hook_revert(EmfHook *hook);
bool            hook_is_applied(const EmfHook *hook);
EmfSettingBool *get_setting_bool(EmfVec id, EmfVec key);
