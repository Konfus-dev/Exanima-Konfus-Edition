BLOOD GALORE 1.0.0 - liquid blood (Exanima: Konfus Edition)
Requires Exanima 0.9.5.2 x64 and Hearth Loader 0.9.32 or later.
On Windows, also the Microsoft Visual C++ 2015-2022 runtime (x64), which most PCs have.

WHAT IT DOES
Blood Galore replaces Exanima's blood with real liquid: wounds spray and drip blood
that splashes, pools, runs down walls and stains floors, walls and objects. Bloody
weapons fling strings of blood when swung. Its blood engine is penni's Cruor 1.0.1
(unchanged), run on Hearth Loader instead of the Exanima Modding Toolkit, with a
testing mode and blood on characters added. It replaces Cruor; your settings carry over.

ON / OFF
F10 -> Mods -> Blood Galore - liquid blood (applies next start).
In game: F5 switches Blood Galore's blood off (the game's own blood) and on again.

SETTINGS (F10 -> Blood Galore)
amount, force, spread, drop size, splat size, gravity, stickiness, drip time, darkness,
drip amount, hit impact, cast-off and cast-off string. Change them and press Apply;
they take effect at once. The numpad still works too (8/2 pick a setting, 4/6 change
it, 5 reset it) and the F10 page follows along.
"Testing mode": switch it on (and Apply) and your character sprays blood continuously,
turning all the way round (a full circle every 1.5 s), with every other burst shot up
over your head so it rains back down on you - no health is lost. Switch it off
(and Apply) to stop. It stays as you set it.

KEYS (change them in F10 -> Keybinds)
  F5   blood on / off
  F6   clear all blood
F10 is Hearth's menu.

FILES
Settings and logs: HearthLoader\Config\BloodGalore (Cruor-settings.txt, Cruor-log.txt).

BLOOD ON CHARACTERS
Blood that hits a character stains them - you, Darrinette and everyone else. (Cruor 1.0.1
misread Exanima 0.9.5.2's character list, so this didn't happen; fixed here.)

HOW IT WORKS
A small stand-in for EMTK's framework (emf.dll) gives Cruor what it expects, and every
change to the game goes through Hearth: CALL hooks where the game calls the functions
Cruor hooks, one pointer hook, and one code patch. Checked for Exanima 0.9.5.2 only;
on another version Blood Galore stays off and the game's own blood is used.

CREDITS
Cruor by penni - https://www.nexusmods.com/exanima/mods/20
Exanima Modding Toolkit (EMTK) - https://github.com/ExanimaModding/Toolkit
Hearth Loader by ColtonDev (MIT). Blood Galore by Konfus.
