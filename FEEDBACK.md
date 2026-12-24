# Feedback

User feedback to look at.

Nothing open.

## Addressed

### After 0.2.27 (feedback of 2026-11-18 and 2026-11-19)

Pictures:

- [x] Picture effects: Rotation and Waver refused negative values. In the games of the Maniac
  Patch they go from -10000 to 10000: below 0, the picture turns the other way.
- [x] Values out of range: in the games of the Maniac Patch, the windows of the commands take
  any 32-bit number typed, as the patch's editor does (its fields go from -2147483648 to
  2147483647). A number out of the usual range has a red "!" beside it; the buttons, the
  wheel and the sliders stay within the range.
- [x] The negative indices of self switches and variables: in the games of the Maniac Patch, -1
  is self switch (variable, string variable) 1 of the event, as the test suite's map 31 uses
  them. Typed in the search of a list, and shown by name: "-0001: Self switch 1".
- [x] Show Picture's preview plays the animation of a spritesheet, at its speed in the game.

EasyRPG-only database options:

- [x] Every easyrpg_ field of the database can be edited: the EasyRPG Properties of heroes,
  monsters, skills, items, conditions and terrains; Save files and More Options... on the
  System page; the facing directions, gauges and rows on the Battle Screen page.

Resources:

- [x] Subfolders of the resource folders, in the pickers (a tree of folders with their number of
  files), the Resource Manager, the Jukebox, the previews, the export and Import Project. The
  names chosen have a \ (`Variated\cardplace1`), as the Maniacs editor writes them; those
  with a / are read too.

Call Command (Maniac Patch):

- [x] Load a command: "Load Copied Command" in the window, or "Convert to Call Command" in the
  right-click menu of the list.
- [x] Choose the command by its name; the name of each parameter in the command called is beside
  its value.
- [x] The other way: "Convert to <the command>", when every value is a constant; else the menu
  says which value is not.


### 2026-11-09 (0.2.14)

- [x] You can't navigate with the arrow keys after typing an event name. Event Commands:
  Tab (or Down) goes from the search to the results, the arrows go through them.
- [x] In RPG Maker 2003 the game's own files appear before the RTP ones; here they are
  sorted by name only. The file pickers, the Resource Manager and the Jukebox list the
  game's files first.
- [x] Maybe add a details header to every source, clickable to change how the files are
  sorted. Resource Manager and Jukebox: a click on a column's title sorts by it.

### Variables, switches and values (feedback of 2026-11-18)

- [x] The tester asks whether the drop-down and the "..." of a variable or switch do the
  same thing (both pick an entry; the "..." window also renames the entries): say the
  difference in their tooltips, or keep one of them. The "..." says it opens the window of
  the switches (variables...) to choose one or to rename them.
- [x] Show the names of switches, variables and string variables everywhere they appear,
  not only their numbers (the Maniacs editor does; the tester misses it most).
- [x] Let the user type a variable or switch number straight into its field, instead of
  always picking it from the pop-up window (RefComboBox). The Maniacs editor (Control
  Variables, Target "Single"): a spin box with the number (typed in, its arrows, or
  scrolled), then a field with the number and the name ("0008:x") and a "..." button for
  the window; no window to open just to change the number. Typing a number in the box
  chooses that entry; the command lines show the names.

Fixed in 0.2.21 (feedback of 2026-11-18).

### Variables, switches and values

- [x] Picking a variable or switch: the "file icon" button of the box takes a while to open,
  the "..." does not (perhaps because of the number of variables of the game: measure it on
  a game with many). The file icon is the box's drop-down arrow (RefComboBox: the searchable
  list under the box), drawn on Linux as a blank page, the placeholder of a missing icon
  (screenshot from the tester: "..." then a grey page). The icon theme is likely missing in
  the AppImage, as for the spin boxes' arrows: fix the arrow icons there.
- [x] Bug, the entry picker window ("..."; Linux): with "0008" typed in its search, the list
  shows 0008: x then 0080... 0805. Clicking 0008: x selects another line (0086: panel slot
  6), and double-clicking 0008 still chooses 0086. The click lands on the wrong line of
  the searched list (as the database lists' search once did, fixed in 0.2.12). In 0.2.22,
  fixed for every database list (their "index" role renamed "row").
- [x] Spin boxes: a value typed in (a variable operand...) is not taken by the + and -
  buttons, which put the previous value back.
- [x] Spin boxes: the + and - buttons show no arrow in the Linux AppImage, so it is hard to
  tell what they do (check the icons there). The tester is not used to drag-scrubbing values
  either (a preference: the buttons stay side by side, with drag-scrub).

### Pictures

- [x] Spritesheets of pictures are not recognized, though the changelog says they are
  (Show Picture, Advanced tab: RPG Maker 2003 1.12's spritesheet, PictureEditor.qml).

### Battle system

- [x] In an RPG Maker 2003 game with the EasyRPG Extensions, the skills' battle messages stay
  greyed after switching to RPG Maker 2000's battle system. Check that the Skills page follows
  Database > System > EasyRPG Player > Battle system (0.2.17), in the same database window too
  (SkillPage.qml, has2kMessages). The other way round too: RPG Maker 2003's messages
  (Skill easyrpg_battle2k3_message) in a 2000 battle system.

### Event Commands window (0.2.23)

- [x] Control Switches and Control Variables are on the Messages & Party tab: the tester
  looked for them on Flow & System (and is not used to the tabs' layout yet). Editor
  Settings › Display › Event Commands window: "By topic" moves them, with Timer Operations,
  to Flow & System; RPG Maker 2003's order (1.0.8) stays the default.

### Map (feedback of 2026-11-19)

- [x] Ctrl + mouse wheel zoomed out only down to 1/2. On a screen scaled at 125 % the ratios
  1/2 and 3/4 were rounded to the same zoom, and the wheel stopped there (at 150 %, zooming
  in stopped before 1/1). Each ratio has a zoom of its own now, whatever the scaling.
- [x] What are the tiles at the top of the palette? The eraser: its tooltip and the help say
  what it does on each layer.
- [x] A quick way back to the event layer: a double click with the middle button goes to it,
  and from it back to the layer of tiles edited before.

### Chipset tab (feedback of 2026-11-19)

- [x] Zoom into the tileset: Zoom In and Zoom Out, Ctrl + wheel, a pinch. The page opens with
  bigger tiles and remembers its zoom.
- [x] The passability symbols looked broken on Linux. They were characters of the fonts
  installed, drawn at one size then stretched to the screen's scaling. They are shapes now,
  drawn at the resolution of the screen, over tiles kept to whole pixels.

### New Project (feedback of 2026-11-19)

- [x] What is the tile size setting (Advanced tab) for? Every RPG Maker 2000/2003 version
  and EasyRPG Player draw 16 px tiles only: the setting is gone.

### Database (0.2.23)

- [x] Skills, Using Message › Failure showed garbled text in bismillahdventure: the game's
  Vocabulary still has RPG Maker's Japanese battle messages, which the Vocabulary page hid
  in an RPG Maker 2003 game. It now shows RPG Maker 2000's battle terms when the game uses
  RPG Maker 2000's battle system (EasyRPG Player's option).
