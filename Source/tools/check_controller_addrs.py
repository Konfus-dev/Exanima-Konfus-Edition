#!/usr/bin/env python3
"""check_controller_addrs.py - check Better Controls's game addresses still hold
the code they were found at (Exanima 0.9.5.2 x64, EX-00602000-F12F27F3).

Usage:  python3 -I check_controller_addrs.py <Exanima.exe>
Prints "OK name" or "MISMATCH name" per entry; exits 1 on any mismatch.
No dependencies (reads the PE section table itself). Findings and what each
entry proves: docs/reference/exanima-controller-re.md; the RVAs: mods/BetterControls/gameaddr.h.
"""
import struct
import sys

# (name, RVA, expected bytes as hex) - whole instructions taken from 0.9.5.2
TABLE = [
    ('pad_poll_site', 0xAA225, 'e8364a1800'),
    ('journal_store', 0x13A384, '48890565623b00'),
    ('dialogue_store', 0x1C2C3A, '4889056f743a00'),
    ('endsession_store', 0x124C9A, '4889050fb53c00'),
    ('charcreation_store', 0x12C267, '48890502413c00'),
    ('mainmenu_store', 0x122C6A, '488905ffd43c00'),
    ('gametips_store', 0x131EB2, '48890507e63b00'),
    ('movementa_focus_gate', 0xAA085, '488b05f4083f00483b05fd5b4400'),
    ('ctl_poll_focus_gate', 0x11EF4A, '488b052fba3700483b05380d3d00'),
    ('swap_call_site', 0x2699B, 'e8c0b4ffff'),
    ('swap_wrapper', 0x21E60, '488d6424d848833d936a470000740f488b0d9a774700'),
    ('frame_from_wndproc', 0x234E9, 'e8d22e0000'),
    ('wndproc_wheel', 0x2316C, '488b050d784700488b80280100004889050f664700488d45e8'),
    ('wndproc_setcursor', 0x231B5, '833d448d2800007c168b153c8d2800488d0505654700488b0cd0e85ce9fdff'),
    ('set_cursor_shape', 0x24810, '5356488d6424d889cb3b1de17628007457'),
    ('cursor_client_get', 0x22710, '5356488d6424d84889cb4889d6'),
    ('cursor_client_set', 0x22780, '488d6424d8894c242089542424488d542420488b0dd76d4700e8c2f3fdff'),
    ('bindings_apply', 0x118C85, '8b0db5e71900e8b0ffffff89054ae619008b0da8e71900'),
    ('bind_scan_to_vk', 0x118C40, '53488d6424e089c82500c00000760b89c8'),
    ('bind_row_labels', 0xA78B9, '8b1531543f00'),
    ('movementa_keybits', 0xAA10A, '8b0dd0d12000e83b79f5ff6685c07d09'),
    ('orbit_look_bits', 0x11EF68, '8b0de2831900e8dd2aeeff'),
    ('interact_poll', 0x11A8E9, '0fb70d80ca1900e85b71eeff'),
    ('key_handler', 0x120AA0, '535756488d6424e0'),
    ('key_handler_install', 0x1228D6, '488d0dc3e1ffff4889884802000048899050020000'),
    ('toggle_combat_key', 0x120C6A, '663b051f671900751780bbae00000000'),
    ('combat_set', 0x11FED0, '53488d6424d04889cb'),
    ('combat_flag_write', 0x11FF08, '8893ae000000'),
    ('combat_mirror', 0x1200E6, '8a83ae0000008882fe120000'),
    ('hover_pick', 0x11A799, 'e89253f7ff'),
    ('pick_fn', 0x8FB30, '554889e5488da42490feffff'),
    ('pick_filter', 0x11A590, '30c08b510c83e210'),
    ('node_root', 0x4FCB0, '4889c8eb0a0f1f00488b8028010000488b9028010000'),
    ('pick_classify', 0x118F80, '535756488d6424c04889cb31f6'),
    ('gameedit_hover_install', 0x1191EA, '488d059f140000'),
    ('world_to_cam', 0x18960, '410f1018f30f7e02f30f104a08'),
    ('cam_to_screen', 0x4C5F0, '488d6424e84889c8498b0848890c24'),
    ('reticle_project', 0xBF94B, '488b053e034300488b80c00100004c8d4040488d542438488d4c2444e8f48ff5ff4c8d442444488d542444488b0d13034300e86eccf8ff'),
    ('reticle_store', 0xBF9BA, 'f30f108348090000f3480f2dc0890583d43d00f30f10834c090000f3480f2dc0890580d43d00'),
    ('hover_form_test', 0x11F067, '488b05f2b83700488b4030483b05170c3d00'),
    ('set_focus', 0x29AA0, '554889e5488d6424c048894df8'),
    ('activate_task', 0x29D90, '5357564154488d6424d84889cb'),
    ('task_front', 0x29EC0, '30c0817964001000007515488b9128010000488b92b0000000'),
    ('inventory_lookup', 0x132910, '31c04c8b15676e3600418b92a800000083ea0185d20f8c7100000041b8ffffffff0f1f80000000004183c0014d8b9ab0000000'),
    ('camera_turn_call', 0xBF76F, '488b05fa054300488b5048488d4c2438e8dc0cfdff'),
    ('camera_turn_fn', 0x90460, '53488d6424c0'),
    ('desc_card_fn', 0x10DE60, '554889e5488d642490'),
    ('desc_card_place', 0x10E4A0, '8956208946244889f1488b06ff90b0010000'),
    ('desc_card_same_type', 0x10DF28, '81b8b800000012201cce'),
    ('ansistr_assign', 0x80F0, '5356488d6424d84889cb4889d6483b3374256690'),
    ('item_part_fn', 0x1041B0, '5356488d6424c889d3488d542420e8edfbffff84'),
    ('gear_worn_count', 0x116490, '48638384000000'),
    ('gear_cover_test', 0x115F3A, '498b4cc6f8488b44d3084821c8763b'),
    ('gear_hands', 0x10AB37, '837cc36400'),
    ('pick_filter_dbl', 0x11A520, '5356488d6424d84889cb4030f68b430825004000007442904889d9e87057f3'),
    ('container_flags', 0x11DDAD, '8b470825007000003d00400000'),
    ('container_part', 0x11DDEA, '8b8f80010000ba00000200'),
]


def rva_reader(data):
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    if data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('not a PE file')
    nsec = struct.unpack_from('<H', data, pe + 6)[0]
    optsize = struct.unpack_from('<H', data, pe + 20)[0]
    sec = pe + 24 + optsize
    secs = []
    for i in range(nsec):
        o = sec + 40 * i
        vsize, va, rawsize, rawptr = struct.unpack_from('<IIII', data, o + 8)
        secs.append((va, max(vsize, rawsize), rawptr, rawsize))

    def read(rva, n):
        for va, size, rawptr, rawsize in secs:
            if va <= rva and rva + n <= va + size:
                off = rva - va
                if off + n > rawsize:
                    return None
                return data[rawptr + off:rawptr + off + n]
        return None
    return read


def main(argv):
    if len(argv) != 2:
        print(__doc__.strip())
        return 2
    with open(argv[1], 'rb') as f:
        read = rva_reader(f.read())
    bad = 0
    for name, rva, hexbytes in TABLE:
        want = bytes.fromhex(hexbytes)
        got = read(rva, len(want))
        if got == want:
            print('OK', name)
        else:
            bad += 1
            print('MISMATCH', name, '(0x%X: want %s, got %s)' % (rva, hexbytes, got.hex() if got else 'nothing'))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
