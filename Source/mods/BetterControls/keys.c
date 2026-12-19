#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "keys.h"

static const char *const k_id[GC_NKEYACT] = {
    "Forward", "Back", "Left", "Right", "Run", "Crouch", "OrbitCamera", "CursorLook", "Interact",
    "ToggleCombat", "Inventory", "Skills", "Journal", "AltAttack", "SwitchEquipped", "Talk",
    "PowerBar", "PowerTree", "PrevPower", "NextPower", "UsePower", NULL, "FlipWeapon", "LockOn", "Transfer", "Equip", "Jab", "Overhead" };
static const char *const k_label[GC_NKEYACT] = {
    "Forward", "Back", "Left", "Right", "Run / sprint", "Crouch", "Orbit camera", "Cursor look",
    "Grab (interact key)", "Combat on/off", "Inventory", "Skills", "Journal", "Alternate attack",
    "Switch equipped", "Talk", "Power bar", "Power tree", "Previous power", "Next power", "Use power",
    NULL, "Flip weapon", "Lock on (combat)", "Transfer (hold + click)", "Equip (hold + click)", "Jab (combat)", "Overhead (combat)" };

int gc_keyact_game(int i) { return i >= 0 && i < GC_KEY_LOCK_ON && i != 21; }
int gc_keyact_mode(int i)
{
    if (i == GC_KEY_LOCK_ON || i == GC_KEY_JAB || i == GC_KEY_OVERHEAD) return 1;
    if (i == GC_KEY_TRANSFER || i == GC_KEY_EQUIP) return 3;
    return -1;
}

const char *gc_keyact_id(int i) { return i >= 0 && i < GC_NKEYACT ? k_id[i] : NULL; }
const char *gc_keyact_label(int i) { return i >= 0 && i < GC_NKEYACT ? k_label[i] : NULL; }
int gc_keyact_from_id(const char *id)
{
    for (int i = 0; id && i < GC_NKEYACT; i++) if (k_id[i] && !strcmp(k_id[i], id)) return i;
    return -1;
}

static const struct { unsigned vk; const char *n; } k_named[] = {
    { 0x01, "Mouse1" }, { 0x02, "Mouse2" }, { 0x04, "Mouse3" }, { 0x05, "Mouse4" }, { 0x06, "Mouse5" },
    { 0x08, "Backspace" }, { 0x09, "Tab" }, { 0x0D, "Enter" }, { 0x10, "Shift" }, { 0x11, "Ctrl" },
    { 0x12, "Alt" }, { 0x13, "Pause" }, { 0x14, "CapsLock" }, { 0x1B, "Esc" }, { 0x20, "Space" },
    { 0x21, "PageUp" }, { 0x22, "PageDown" }, { 0x23, "End" }, { 0x24, "Home" }, { 0x25, "Left" },
    { 0x26, "Up" }, { 0x27, "Right" }, { 0x28, "Down" }, { 0x2D, "Insert" }, { 0x2E, "Delete" },
    { 0x6A, "NumMultiply" }, { 0x6B, "NumAdd" }, { 0x6D, "NumSubtract" }, { 0x6E, "NumDecimal" },
    { 0x6F, "NumDivide" }, { 0xA0, "LShift" }, { 0xA1, "RShift" }, { 0xA2, "LCtrl" }, { 0xA3, "RCtrl" },
    { 0xA4, "LAlt" }, { 0xA5, "RAlt" } };

int gc_key_name(unsigned vk, char *b, int cap)
{
    if (!vk || vk > 0xFF || cap < 8) { if (cap > 0) b[0] = 0; return 0; }
    for (unsigned i = 0; i < sizeof k_named / sizeof k_named[0]; i++)
        if (k_named[i].vk == vk) return snprintf(b, cap, "%s", k_named[i].n);
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return snprintf(b, cap, "%c", (char)vk);
    if (vk >= 0x70 && vk <= 0x87) return snprintf(b, cap, "F%u", vk - 0x6F);
    if (vk >= 0x60 && vk <= 0x69) return snprintf(b, cap, "Num%u", vk - 0x60);
    return snprintf(b, cap, "VK_%02X", vk);
}

int gc_key_from_name(const char *n)
{
    if (!n || !*n) return -1;
    for (unsigned i = 0; i < sizeof k_named / sizeof k_named[0]; i++) if (!strcasecmp(k_named[i].n, n)) return (int)k_named[i].vk;
    if (!n[1]) {
        char c = n[0];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return c;
        return -1;
    }
    char *e;
    if ((n[0] == 'F' || n[0] == 'f') && n[1] >= '1' && n[1] <= '9') {
        long f = strtol(n + 1, &e, 10);
        if (!*e && f >= 1 && f <= 24) return 0x6F + (int)f;
    }
    if (!strncasecmp(n, "Num", 3) && n[3] >= '0' && n[3] <= '9' && !n[4]) return 0x60 + n[3] - '0';
    if (!strncasecmp(n, "VK_", 3)) {
        long v = strtol(n + 3, &e, 16);
        if (!*e && e != n + 3 && v > 0 && v <= 0xFF) return (int)v;
    }
    return -1;
}
