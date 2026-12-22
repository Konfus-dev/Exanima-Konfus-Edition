SAVE BACKUPS 1.0.0 - copies of your saves, a Hearth Loader mod (Exanima: Konfus Edition)
Requires Exanima 0.9.5.2 x64 and Hearth Loader.

WHAT IT DOES
Exanima keeps one save per character and deletes it when you die. This mod copies your
save and its checkpoint each time the game writes them (when you quit to the menu, and at
checkpoints), so you can go back to an earlier one.

THE SAVES TAB (F10 -> Saves)
  Back up saves: on / off      switch the copying off (the copies you have stay)
  Copies kept of each save     the newest 3-100 are kept (20 to start); older ones are deleted
  The list                     every copy, newest first: slot, save or checkpoint, when
  Restore this one             puts that copy back. Do it from the main menu, then Continue.
                               What's there now is backed up first, so a restore can be undone.
  Back up now                  copies your saves straight away

  Save = where you quit. Checkpoint = where the game sends you after dying.

WHERE
  Copies:    %APPDATA%\Exanima\Backups\ExanimaNNN\  (one folder per save slot)
  Settings:  HearthLoader\Config\SaveBackups\SaveBackups.ini
  Linux (Proton): the APPDATA folder is in Steam's compatdata/362490 prefix.

The mod only copies files; it changes nothing in the game.
