# controls.ini: the game's controls

Written by Gauntlet Launcher (Controls page) and read by the PC port at start (`port/sdk/pad.c`). It sits in the game
folder, beside `GauntletDL.exe`. Windows ini format, UTF-8. Every key is optional: a missing file, section or key means
the default below, which is the port's own layout, so the game plays as before until something is changed. The comments
below are for this page only: the launcher writes none, and GetPrivateProfileString would not strip them.

```ini
; No [PlayerN] sections: the game gives devices to players as they join (Start on the title screen is player 1,
; Start on a free device during play joins the next player, the pause menu's Change Input moves a player). Older
; files may still have [Player1]-[Player4] Keyboard=/Controller=; the game ignores them.
; The jobs after each key are those of the Default control style (src/code/game/controls.c special_btn_masks,
; pmotion.c, player.c mini_inventory_update); Arcade, Robotron and One Handed move attack, magic, turbo and charge.
; The Controls page shows these jobs as the row names; the keys keep the GameCube names the game reads.
[Keyboard]        ; Windows virtual-key codes, decimal; up to three per input, comma-separated; empty: unbound
                  ; mouse buttons too, physical ones (a swapped-buttons setting is honoured):
                  ; 1 left, 2 right, 4 middle, 5 back side button, 6 forward side button
                  ; keys push the stick all the way (a full run)
StickUp=87        ; W   (the control stick, full tilt)
StickDown=83      ; S
StickLeft=65      ; A
StickRight=68     ; D
; the actions: each presses whichever GameCube button the player's in-game control style (Default, Arcade, Robotron,
; One Handed) gives it, so a key does the same job in every style. Keys and mouse buttons share the row.
QuickAttack=74,32,1  ; J, Space, left mouse      attack; accept in menus (always the A button)
HeavyAttack=73,2     ; I, right mouse            heavy attack
Magic=76,4           ; L, middle mouse           magic
Turbo=75,5           ; K, mouse back             turbo (hold with attack), block
Charge=81,6          ; Q, mouse forward          charge
; GameCube buttons the keyboard binds only through the actions above: the launcher writes them empty so the game's
; own defaults for them stay off. A file from before this change that binds them has their keys moved into the
; action's row by the launcher (button keys first, then the action's own, three at most).
A=
B=
X=
Y=
L=
Z=85              ; U             team combo (power bar half full, next to another hero)
R=69              ; E             strafe (Default and Arcade styles; turbo in Robotron and One Handed)
Start=13,27       ; Enter, Esc    pause menu (Enter accepts and Esc goes back in menus)
DUp=38            ; Up arrow      item bar: open, then use the chosen item
DDown=40          ; Down arrow    item bar: close
DLeft=37          ; Left arrow    previous item
DRight=39         ; Right arrow   next item
; aiming, keyboard and mouse only (no [Controller] entry)
AimMode=84        ; T             switches between cursor aim and movement aim
CursorAim=1       ; 1: cursor aim (the hero faces and attacks toward the pointer), 0: movement aim (attacks go
                  ;    where the hero faces). The game writes this key when AimMode is pressed; the launcher
                  ;    shows it as "Default to Cursor Aim" and keeps it when it rewrites the file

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
generic controllers through SDL2, with XInput as the fallback: `SDL2.dll` (SDL2 2.32.10, win32-x86) must sit beside
`GauntletDL.exe`, and without it only XInput controllers work. The sticks are fixed: the left stick is the control
stick and the right stick is the C-stick. Unknown names and codes are ignored.

Which device a player uses is decided in the game as players join, not in this file.

The launcher's Controls page hears Xbox-style (XInput) controllers when a button is pressed; for any other controller it
offers the sixteen positions to pick from.
