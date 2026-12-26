# controls.ini: the game's controls

Written by Gauntlet Launcher (Controls page) and by the game (main menu > Options > Controls), and read by the PC port at start (`port/sdk/pad.c`). It sits in the game
folder, beside `GauntletDL.exe`. Windows ini format, UTF-8. Every key is optional: a missing file, section or key means
the default below, which is the port's own layout, so the game plays as before until something is changed. The comments
below are for this page only: the launcher writes none, and GetPrivateProfileString would not strip them.

```ini
; No [PlayerN] sections: the game gives devices to players as they join (Start on the title screen is player 1,
; Start on a free device during play joins the next player, the pause menu's Change Input moves a player). Older
; files may still have [Player1]-[Player4] Keyboard=/Controller=; the game ignores them.
; The game's other control styles (Arcade, Robotron, One Handed) are not used on the PC: the jobs after each key are those of
; the Default style. The Controls page shows these jobs as the row names; the keys keep the GameCube names the game reads.
[Keyboard]        ; Windows virtual-key codes, decimal; up to three per input, comma-separated; empty: unbound
                  ; mouse buttons too, physical ones (a swapped-buttons setting is honoured):
                  ; 1 left, 2 right, 4 middle, 5 back side button, 6 forward side button
                  ; 256 the wheel turned up, 257 turned down: one notch is one short press, only while playing
                  ; (in menus the wheel moves through the menu). Versions before beta5 pass over these two
                  ; keys push the stick all the way (a full run)
StickUp=87        ; W   (the control stick, full tilt)
StickDown=83      ; S
StickLeft=65      ; A
StickRight=68     ; D
; the actions: each presses the GameCube button that does it. Keys and mouse buttons share the row.
QuickAttack=74,32,1  ; J, Space, left mouse      attack; accept in menus (always the A button)
HeavyAttack=73,2     ; I, right mouse            heavy attack
Magic=76,4           ; L, middle mouse           magic
Turbo=69,5           ; E, mouse back             turbo (hold with attack), block
Charge=81,6          ; Q, mouse forward          charge
; GameCube buttons the keyboard binds only through the actions above: the launcher writes them empty so the game's
; own defaults for them stay off. A file from before this change that binds them has their keys moved into the
; action's row by the launcher (button keys first, then the action's own, three at most).
A=
B=
X=
Y=
L=
Z=67              ; C             team combo (power bar half full, next to another hero)
R=16              ; Shift         strafe
Start=13,27       ; Enter, Esc    pause menu (Enter accepts and Esc goes back in menus)
DUp=82            ; R             item bar: open, then use the chosen item
DDown=70          ; F             item bar: close
DLeft=49,256      ; 1, wheel up   previous item
DRight=50,257     ; 2, wheel down next item. Turning the wheel on these two also opens a closed item bar
Wheel=1           ; the rows above say what the wheel does. Missing (a file from before beta5): the wheel is added to DLeft
                  ;               and DRight when it has no other job and there is room; nothing else changes
; aiming, keyboard and mouse only (no [Controller] entry)
AimMode=84        ; T             switches between cursor aim and movement aim
CursorAim=1       ; 1: cursor aim (the hero faces and attacks toward the pointer), 0: movement aim (attacks go
                  ;    where the hero faces). The game writes this key when AimMode is pressed; the launcher
                  ;    shows it as "Default to Cursor Aim" and keeps it when it rewrites the file
Chat=9            ; Tab           online: opens and closes the chat (Enter sends, Esc closes). A key that writes a letter only
                  ;               opens it. Missing in a file that uses Tab for something else: no key

[Controller]      ; for each GameCube button, the controller button by its Xbox position, up to two; empty: none
A=A
B=B
X=X
Y=Y
Z=RB,Back
L=LT              ; LT/RT: pressed past 160 of 255 (the analog value still goes to triggerLeft/Right)
R=RT
Start=Start
DUp=DUp
DDown=DDown
DLeft=DLeft
DRight=DRight
```

Controller button names are Xbox positions, whatever the controller: `A B X Y LB RB LT RT Back Start LS RS DUp DDown
DLeft DRight` (A is the bottom face button, Y the top one). The game reads Xbox, PlayStation 3/4/5, Switch Pro and
generic controllers through SDL2, with XInput as the fallback: `SDL2.dll` (SDL2 2.32.10, win32-x64) must sit beside
`GauntletDL.exe`, and without it only XInput controllers work. The sticks are fixed: the left stick is the control
stick and the right stick is the C-stick. Unknown names and codes are ignored.

Both Controls pages have a "Bind Controls" button that opens the bind screen: a picture of the keyboard and mouse or of the
controller (Steam Deck, Xbox, PlayStation, Switch; `port/host/padart.c` draws it for both) with a row per action. A button that
is already in use changes places with the old one, so nothing is lost by accident. Controllers have two ready layouts,
"Original" and "Thumbs on Sticks" (attacks also on the shoulder buttons). The game changes only the section it shows
and keeps lines it does not know. Controls in the pause menus change only that hero (kept with the hero's save), not this file.

Which device a player uses is decided in the game as players join, not in this file.

On Windows the launcher hears Xbox-style (XInput) controllers when a button is pressed; for any other controller, click the button
in the picture, or start the small window: the game in it hears every controller and tells the launcher.

"Try the controls" on the launcher's bind screen runs the real game without a window of its own (`-tryout`, `port/host/tryout.h`) and
shows its pictures in the page. No level is loaded: the hero saved last (any hero when none is saved) stands in an empty room, with
the moves' effects and endless Turbo. No sound, and nothing is saved. It is the same room as on the game's own bind screen
(`port/host/heroview.c`). It ends when the page is left, with Stop, and when Play is pressed.
