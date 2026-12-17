MOD_NAME=CruorHearth
MOD_SOURCES="host.c keys.c settings.c settings_file.c spin.c"
MOD_LIBS="-luser32"
mod_extra() {   # the EMTK stand-in, next to cruor.dll
    mkdir -p "$OUT/Cruor"
    $CC $CF -o "$OUT/Cruor/emf.dll" emf/emf.c emf/emf.def
}
