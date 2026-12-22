/* Better Controls - Exanima 0.9.5.2 x64 game addresses (EX-00602000-F12F27F3).
 * RVAs from Exanima.exe's base. Found by static analysis (Task 1); details, excerpts
 * and confidence in docs/reference/exanima-controller-re.md. Code sites are checked by
 * tools/check_controller_addrs.py. Every function listed must be called on the game
 * thread (the window thread: the frame runs inside the game's window procedure). */
#ifndef GC_GAMEADDR_H
#define GC_GAMEADDR_H

#define GC_GAME_VERSION L"EX-00602000-F12F27F3"

/* ---- hook sites (Hearth CALL hooks) ---- */
#define GC_RVA_PADPOLL_SITE      0xAA225   /* CALL in the input poll (MovementA) -> pad poller; runs only while the 3D view has focus */
#define GC_RVA_PADPOLL_FN        0x22EC60  /* the pad poller (no args, no return) */
#define GC_PADPOLL_SITE_BYTES    "\xe8\x36\x4a\x18\x00"
#define GC_RVA_FRAME_SWAP_SITE   0x2699B   /* CALL in the frame function -> swap wrapper; every drawn frame, GL context current (Cruor hooks it too) */
#define GC_RVA_FRAME_SWAP_FN     0x21E60   /* swap wrapper: calls [GC_RVA_SWAPBUFFERS_PTR] (no args) */
#define GC_FRAME_SWAP_SITE_BYTES "\xe8\xc0\xb4\xff\xff"
#define GC_RVA_SWAPBUFFERS_PTR   0x498900  /* game's wglSwapBuffers pointer; Hearth owns it (var.Gl.SwapBuffersPtr) - don't touch */

/* ---- movement / aim (from the trial) ---- */
#define GC_RVA_MOVE_VEC          0x5B29F0  /* float[3] move, world, y = 0, length 0..1 */
#define GC_RVA_AIM_VEC           0x5B2A00  /* float[3] aim, world, y = 0, length 0..1 */
#define GC_RVA_RUN_BYTE          0x5B2A10  /* uint8 run */
#define GC_RVA_SPRINT_BYTE       0x5B2A20  /* uint8 sprint */
#define GC_RVA_KEY_BITS          0x49CDC0  /* uint32 game key state bits (1 W .. 0x200 Cursor Look) */
#define GC_RVA_MOUSE_BITS        0x49CDD0  /* uint32 game mouse bits (1 LMB, 2 RMB) */
#define GC_RVA_CURSOR_X          0x49CE50  /* int32 game cursor client x; while the pad aims, the projected aim point = the reticle */
#define GC_RVA_CURSOR_Y          0x49CE60  /* int32 game cursor client y */
#define GC_RVA_CONTROLLER_MODE   0x2B72D0  /* uint8 the game's "Controller mode enabled" option (pad aim is ignored when 0) */
#define GC_RVA_PLAYER            0x4F0830  /* TSGCharacter* player */
#define GC_RVA_CURSOR_DRAW_FN    0x13E9C0  /* draws the game's own in-world pointer (cursor shape -2); no arguments */
#define GC_RVA_CURSOR_COLOUR     0x2B9300  /* RGBA the drawn pointer copies (ff cd 4c ff, amber); 0x2B92F0 red = combat stance */
#define GC_RVA_CURSOR_DRAW_PTR   0x499930  /* the game calls the pointer drawing through this (set once at 0x13F24F) */
#define GC_RVA_CONTROL           0x4EFD70  /* TPlayerControl* (Hearth var.CtlPtr) */
#define GC_RVA_GAMEEDIT          0x4EFDD0  /* TGameEditControls* (hover/use logic of the 3D view) */
#define GC_RVA_VIEWPORT          0x4EFC90  /* T3DViewport* (the 3D view form) */
#define GC_RVA_CAMERA_TURN_FN    0x90460   /* void(float *dir, void *nav): turn the camera; dir = -aim */

/* ---- GUI state ---- */
#define GC_RVA_GUI_FOCUS         0x49A980  /* TGUIForm* with keyboard focus (Hearth var.GuiMain); != viewport = world input off */
#define GC_RVA_GUI_ACTIVE_TASK   0x499780  /* TGUITask* active top-level task (screen) */
#define GC_RVA_GUI_ROOT          0x49A930  /* TGUIForm* root screen (Hearth var.Screen) */
#define GC_RVA_GUI_CURSOR        0x49A960  /* TCursor* the game's mouse object */
#define GC_RVA_GUI_MOUSE_FORM    0x49AA60  /* TGUIForm* form taking mouse buttons; world LMB/RMB only when == viewport */
#define GC_RVA_HWND              0x499570  /* HWND of the game window */
#define GC_RVA_CURSOR_SHAPE      0x2ABF00  /* int32 current Win32 cursor index (-1 = hidden via ShowCursor) */
#define GC_RVA_CURSOR_TABLE      0x4996D0  /* HCURSOR[7] CurDflt, CurUpDn, CurLfRt, CurNWSE, CurDLUR, CurPSel, CurAdd */
#define GC_RVA_SET_FOCUS_FN      0x29AA0   /* void(TGUIForm *f, int idx): set focus (NULL = previous) - read only, don't call */
#define GC_RVA_CURSOR_SET_FN     0x22780   /* void(int x, int y): put the pointer at client x,y (ClientToScreen + SetCursorPos) */
#define GC_RVA_CURSOR_GET_FN     0x22710   /* void(int *x, int *y): pointer client position */

/* window classes: VMT RVAs, compare with *(form) - exeBase */
#define GC_RVA_VMT_TGUITASK      0x2F9280
#define GC_RVA_VMT_INVENTORY     0x3174E8  /* inventory (and the player's own) */
#define GC_RVA_VMT_JOURNAL       0x3176C8
#define GC_RVA_VMT_CHARLOOT      0x317A48  /* containers and bodies */
#define GC_RVA_VMT_ITEMCONTAINER 0x310590  /* TGUIItemContainer: an item list (inventory, loot windows) */
#define GC_RVA_VMT_POPUPDESC     0x3103B0  /* TPopUpDesc: an item's description */
/* item descriptions (cards). A click on an item in a list, on the character picture or in the world shows one:
   0x10EC00(type, flags) after a short timer, or 0x10DE60 at once. A card stays until it's right-clicked; opening
   one closes only a card for the same type, so several can be open. */
#define GC_RVA_DESC_NOW_FN       0x10DE60  /* TPopUpDesc*(int type, int flags): show it now; NULL if the type has none */
#define GC_TAG_DESC              0xCE1C2012u /* their form tag */
#define GC_OFF_DESC_TYPE         0x15C     /* int32 the item type it describes */
#define GC_OFF_DESC_STAMP        0x120     /* int32 fade time, set when it opens (0x10E4BD) */
#define GC_OFF_FORM_FADE         0x11C     /* uint8 0 shown, 1 fading in, 2 closing */
#define GC_OFF_FORM_CAPTION      0x80      /* AnsiString title */
#define GC_OFF_FORM_X            0x20      /* int32 x, y, width, height */
#define GC_RVA_ANSISTR_ASSIGN_FN 0x80F0    /* void(AnsiString *dst, AnsiString src); count -1 = a constant, never freed */
/* item types: 0x1041B0 finds one of a type's data blocks (its data at +8) */
#define GC_RVA_ITEM_PART_FN      0x1041B0  /* void*(int type, uint32 what) */
#define GC_PART_USE              0x10000   /* used by a double click (a key, a lever) */
#define GC_PART_CONTAINER        0x20000   /* a double click opens its window (TPopUpContainer, 0x11DDF0) */
#define GC_OFF_OBJ_FLAGS         0x8       /* world object: & 0x7000 == 0x4000: one that has an item type */
#define GC_OFF_OBJ_TYPE          0x180     /* its item type, 0 = none */
#define GC_PART_APPAREL          0x1000
#define GC_PART_WEAPON           0x4000    /* data +0 & 0x1000000: the card shows no figures */
#define GC_PART_SHIELD           0x8000    /* same flag */
#define GC_OFF_APPAREL_COVER     0x10      /* uint64[20] areas and layers covered, per body part: a piece replaces what
                                              shares a bit with it (0x115E90) */
#define GC_OFF_CHAR_GEAR         0x10A0    /* character -> what it wears and holds: */
#define GC_OFF_GEAR_HANDS        0x64      /* {int32 type, flags}[2] in hand (then [2] put away) */
#define GC_OFF_GEAR_NWORN        0x84      /* int32 count */
#define GC_OFF_GEAR_WORN         0x88      /* {int32 type, flags}* worn */
#define GC_RVA_GUI_POPUPS        0x499790  /* form holding the descriptions (0x10DE60 looks for its own there) */
#define GC_RVA_VMT_CHARVIEW      0x317308  /* TCharacterView: the character picture; a weapon dropped on its left/right half
                                              goes to that hand (0x136F60), apparel anywhere on it is worn */
#define GC_RVA_VMT_SHOP          0x323270  /* trading */
#define GC_RVA_VMT_ARSENAL       0x31EC00  /* TArsenalView (arena): the team's items */
#define GC_RVA_VMT_MANAGE        0x31E0A8  /* TManageForm (arena) */
#define GC_RVA_VMT_MATCHBOARD    0x31E838  /* TMatchBoard (arena) */
#define GC_RVA_VMT_DIALOGUE      0x3276D0  /* TDialogueChoices */
#define GC_RVA_VMT_MAINMENU      0x312ED0
#define GC_RVA_VMT_ENDSESSION    0x313290  /* in-game Esc menu (TEndSessionMenu : TMainMenu) */
#define GC_RVA_VMT_CHARCREATION  0x315280
#define GC_RVA_VMT_CONFIRM       0x315650
#define GC_RVA_VMT_RESETPORTAL   0x315468
#define GC_RVA_VMT_SKILLSELECT   0x317C28
#define GC_RVA_VMT_SKILLUI       0x339508
#define GC_RVA_VMT_THAUMTREE     0x32B620
#define GC_RVA_VMT_MESSAGEBOX    0x2F9840
#define GC_RVA_VMT_SETTINGS      0x3078F0  /* TSGSettingDlg */
#define GC_RVA_VMT_READKEY       0x307710  /* "press a key" while rebinding */
#define GC_RVA_VMT_TRANSITION    0x312CE8
#define GC_RVA_VMT_CONFIRMDLG2   0x31E650  /* TConfirmDialogue */
#define GC_RVA_VMT_CONFIRMDISMISS 0x31E468 /* TConfirmDismissDlg */
#define GC_RVA_VMT_GAMETIPS      0x316698
#define GC_RVA_VMT_HELP          0x328F08  /* THelpScreen */
#define GC_RVA_VMT_HELP2         0x3290E8  /* THelpScreen2 */
#define GC_RVA_VMT_PARCHMENT     0x310B28  /* TPopupParchment: notes and books */
#define GC_RVA_VMT_POPUPCONTAINER 0x310778 /* TPopUpContainer : TGUIItemContainer - a crate, sack or barrel's items;
                                              closes through its close method like TCharLoot (its click handler 0x10E6B0
                                              calls [vmt+0xC8](self, 0)) */
#define GC_RVA_VMT_COMPACTSKILL  0x339708  /* TCompactSkillUI : TSkillUI */
#define GC_RVA_VPTR_COUNT        0x4996B0  /* int: > 0 = the game's pointer read 0x22710 returns VPTR_X/Y instead of the OS cursor
                                              (its own warp-lag fix, set by 0x227C0; the window proc counts it down / clears it on mouse moves) */
#define GC_RVA_VPTR_X            0x4996C0  /* int32 client x */
#define GC_RVA_VPTR_Y            0x4996C4  /* int32 client y */
/* spells (the game's "powers"): the 3D view's key handler 0x120AA0 takes 1-9 (use that one), Next/Previous Power
   only while the power bar shows (0x56A370, set at 0x1D7FE4, cleared at 0x1D7160); Use Power always */
#define GC_RVA_POWER_SLOTS       0x2E8660  /* 9 x 0x14: +4 = the slot's power (0 = empty), bit 0x100000 = the one picked */
#define GC_RVA_POWER_BAR_ON      0x56A370  /* byte: the power bar shows */
#define GC_RVA_NUMBER_MENU_ON    0x569FE0  /* byte: another game menu has 1-9 (0x120AA0 sends them to 0x1BFCC0) */
#define GC_RVA_POWER_CYCLE_FN    0x1D8070  /* void(int dir): pick the next (+1) / previous (-1) power there is; no wrap */
#define GC_RVA_WORLD_TASK        0x4997A0  /* TGUITask * holding the windows over the world (inventory, loot...) */
#define GC_TAG_LOOT              0xCE1C2040u /* form +0xB8 tag of a loot window (TCharLoot: chests, bodies); +0x160 = what it shows */
#define GC_TAG_INVENTORY         0xCE1C2010u /* form +0xB8 tag of an inventory (yours or a companion's) */
#define GC_OFF_INVENTORY_CHAR    0x160     /* TInventory: the character it shows (set at 0x139B7A) */
#define GC_OFF_FORM_TAG          0xB8
#define GC_VSLOT_FORM_CLOSE      0xC8      /* form method (form, 0): how the game closes a loot window (0x138BC0, 0x13F2E0)
                                              and a container popup (0x10E6E1); each class's override ends in the base 0x2C410 */
#define GC_RVA_STEAM_INPUT       0x5B26A0  /* Steam Input handle: non-zero = the pad poll 0x22EC60 runs Steam's path 0x22E2D0 */
#define GC_RVA_NATIVE_PAD_ON     0x4F32F0  /* byte: else the poll runs Exanima's own XInput path 0x22EAD0 (read only at 0x22EC76) */
#define GC_RVA_DIALOGUE_ON       0x569FE0  /* byte: a conversation is running (set 0x1C2C8C, cleared by the close paths 0x1BFB60 & co; world input checks it) */
#define GC_RVA_DIALOGUE_FORM     0x56A0B0  /* TDialogueChoices *: made once, child of the calling form (not of the active task) */
#define GC_OFF_VMT_CLASSNAME     0x18      /* FPC VMT: pointer to the class name (short string) */

/* ---- bindings ---- */
#define GC_RVA_BIND_SCAN         0x2B7440  /* uint32[23] current bindings as scan codes (0x100 = extended, 0x8000|vk = mouse button) */
#define GC_RVA_BIND_SCAN_DEFAULT 0x2B74A0  /* uint32[23] defaults */
#define GC_BIND_COUNT            23
#define GC_RVA_BIND_APPLY_FN     0x118C80  /* refreshes the VK variables below from GC_RVA_BIND_SCAN */
/* VK variables (each 16 bytes apart; read the low 16 bits) */
#define GC_RVA_VK_FORWARD        0x2B72E0
#define GC_RVA_VK_LEFT           0x2B72F0
#define GC_RVA_VK_BACK           0x2B7300
#define GC_RVA_VK_RIGHT          0x2B7310
#define GC_RVA_VK_CROUCH         0x2B7320
#define GC_RVA_VK_RUN            0x2B7330
#define GC_RVA_VK_ALT_ATTACK     0x2B7340
#define GC_RVA_CAM_FOLLOW        0x4EFCB0  /* byte: Exanima's "camera follow" option, live copy (saved one 0x49CCD0).
                                              On, 0xC2790 -> 0xBF480 drags the camera so your facing (char+0xA08)
                                              stays within 0.1*pi of its view - with facing on the pointer in combat,
                                              the camera chases the pointer. */
#define GC_RVA_VK_ORBIT          0x2B7350
#define GC_RVA_VK_CURSOR_LOOK    0x2B7360
#define GC_RVA_VK_INTERACT       0x2B7370
#define GC_RVA_VK_INVENTORY      0x2B7380
#define GC_RVA_VK_TOGGLE_COMBAT  0x2B7390
#define GC_RVA_VK_SKILLS         0x2B73A0
#define GC_RVA_VK_SWITCH_EQUIP   0x2B73B0
#define GC_RVA_VK_FLIP_WEAPON    0x2B73C0
#define GC_RVA_VK_JOURNAL        0x2B73D0
#define GC_RVA_VK_TALK           0x2B73E0
#define GC_RVA_VK_POWER_BAR      0x2B73F0
#define GC_RVA_VK_POWER_TREE     0x2B7400
#define GC_RVA_VK_USE_POWER      0x2B7410
#define GC_RVA_VK_NEXT_POWER     0x2B7420
#define GC_RVA_VK_PREV_POWER     0x2B7430
/* index into GC_RVA_BIND_SCAN for each action */
#define GC_BIND_FORWARD 0
#define GC_BIND_BACK 1
#define GC_BIND_LEFT 2
#define GC_BIND_RIGHT 3
#define GC_BIND_RUN 4
#define GC_BIND_CROUCH 5
#define GC_BIND_ORBIT 6
#define GC_BIND_CURSOR_LOOK 7
#define GC_BIND_INTERACT 8
#define GC_BIND_TOGGLE_COMBAT 9
#define GC_BIND_INVENTORY 10
#define GC_BIND_SKILLS 11
#define GC_BIND_JOURNAL 12
#define GC_BIND_ALT_ATTACK 13
#define GC_BIND_SWITCH_EQUIP 14
#define GC_BIND_TALK 15
#define GC_BIND_POWER_BAR 16
#define GC_BIND_POWER_TREE 17
#define GC_BIND_PREV_POWER 18
#define GC_BIND_NEXT_POWER 19
#define GC_BIND_USE_POWER 20
/* 21 unused */
#define GC_BIND_FLIP_WEAPON 22

/* ---- picking usable objects ---- */
#define GC_RVA_PICK_FN           0x8FB30   /* bool(T3DViewport*, float x, float y, GcHit *out, bool (*filter)(node*)): ray pick at client px */
#define GC_RVA_PICK_FILTER_FN    0x11A590  /* the hover filter the game passes to GC_RVA_PICK_FN */
#define GC_RVA_PICK_FILTER_DBL_FN 0x11A520 /* the same for a double click (0x11DD74) */
#define GC_RVA_PICK_CLASSIFY_FN  0x118F80  /* int(object*): 0 = not usable, else kind (see doc) */
#define GC_RVA_NODE_ROOT_FN      0x4FCB0   /* node* (node*): walk up to the object root */
#define GC_RVA_HOVER_FN          0x11A690  /* the game's hover/use test (event 0x4001 of the 3D view) */

/* ---- world -> client pixels (pure maths, no call needed) ---- */
#define GC_RVA_WORLD_TO_CAM_FN   0x18960   /* void(float out[3], const float p[3], const float *cam40) */
#define GC_RVA_CAM_TO_SCREEN_FN  0x4C5F0   /* void(T3DViewport*, float out[3], const float in[3]) */

/* ---- struct offsets ---- */
#define GC_OFF_CHAR_BEHAVIOUR    0xD40     /* TPlayerBehaviour* */
#define GC_OFF_CHAR_POS          0xAB4     /* float[3] character position */
#define GC_OFF_CHAR_GROUND_Y     0xA60     /* float; aim plane y = this + 80 */
#define GC_OFF_CHAR_AIM_SMOOTH   0xCB0     /* float[3] smoothed aim */
#define GC_OFF_CHAR_AIM          0xCC0     /* float[3] aim target direction */
#define GC_OFF_CHAR_COMBAT       0x12FE    /* uint8 copy of the combat flag (NPCs too: taken as "fighting") */
#define GC_OFF_CHAR_AREA         0x4D0     /* -> the area's character list holder (as Cruor 1.0.1 finds it for 0.9.5.2) */
#define GC_OFF_AREA_NCHARS       0x60      /* int32 count */
#define GC_OFF_AREA_CHARS        0x68      /* TSGCharacter** */
#define GC_OFF_CTL_NAV           0x48      /* TPlayerControl -> nav camera */
#define GC_OFF_CTL_VIEW          0x60      /* TPlayerControl -> 3D view form */
#define GC_OFF_CTL_ACTIONS       0xA8      /* uint32 actions allowed now (2 inventory, 4 use power, 8 talk, 0x10 switch equipped) */
#define GC_OFF_CTL_BLOCKED_AC    0xAC      /* uint8 key actions off when set */
#define GC_OFF_CTL_COMBAT        0xAE      /* uint8 combat stance on (Toggle Combat) */
#define GC_OFF_CTL_BLOCKED_AF    0xAF      /* uint8 key actions and combat toggle off when set */
#define GC_OFF_GAMEEDIT_VIEW     0x18      /* TGameEditControls -> T3DViewport */
#define GC_OFF_GAMEEDIT_HOVER_KIND 0x08    /* uint32 last hover result kind (0 = none) */
#define GC_OFF_GAMEEDIT_HOVER_OBJ  0x10    /* object* last hover target */
#define GC_OFF_VIEW_CAMERA       0x1C0     /* T3DViewport -> TCamera */
#define GC_OFF_VIEW_W            0x19C     /* int32 width px */
#define GC_OFF_VIEW_H            0x1A0     /* int32 height px */
#define GC_OFF_VIEW_PROJ         0x1A8     /* float* projection; [+0xA0] x scale, [+0xB4] y scale */
#define GC_OFF_PROJ_XSCALE       0xA0
#define GC_OFF_PROJ_YSCALE       0xB4
#define GC_OFF_CAM_RIGHT         0x40      /* float[3] screen right */
#define GC_OFF_CAM_UP            0x4C      /* float[3] screen up */
#define GC_OFF_CAM_BACK          0x58      /* float[3] third row (view z; points behind the camera) */
#define GC_OFF_CAM_POS           0x64      /* float[3] camera position */
#define GC_OFF_FORM_VMT          0x00
#define GC_OFF_FORM_VISIBLE      0x79      /* uint8 shown */
#define GC_OFF_FORM_OWNER        0xA0      /* owner (walk up to the TGUITask) */
#define GC_OFF_FORM_NCHILD       0xA8      /* int32 child count */
#define GC_OFF_FORM_CHILDREN     0xB0      /* TGUIForm** children, front first */
#define GC_OFF_FORM_TAG          0xB8      /* uint32 form tag (0xCE1C2010 = inventory window) */
#define GC_OFF_FORM_PARENT       0x128     /* TGUIForm* parent */
#define GC_INVENTORY_TAG         0xCE1C2010u
#define GC_OFF_CURSOR_OVER_FORM  0x30      /* TCursor -> form under the pointer */
#define GC_OFF_CURSOR_SHAPE      0x5C      /* TCursor current shape index */
#define GC_OFF_HIT_NODE          0x00      /* GcHit (0x38 bytes): node* */
#define GC_OFF_HIT_POINT         0x08      /* float[3] world hit point */
#define GC_OFF_HIT_DIR           0x14      /* float[3] ray direction */
#define GC_OFF_HIT_ORIGIN        0x20      /* float[3] ray origin */
#define GC_OFF_HIT_DIST          0x2C      /* float distance */
#define GC_HIT_SIZE              0x38

#endif
