# Building a MUI app with the UP classes

What UP-Demo (`demo/updemo.c`) taught us. Read this before you lay out a new MUI app. Most of it applies to any MUI program on a 640x256 screen.

## Window and root

- **Ask for 48 KB of stack** (`DEMO_STACK_BYTES`). MUI 5 warns below 32000. libnix ignores a `__stack` cookie in this build, so set the stack size in the program.
- **Open at a percentage of the screen, not the whole screen.** Use `MUIV_Window_Width_Screen(70)` and an 80 percent height. A borderless window that covers Workbench looks like a screen of its own. MUI opens the window at that size, or at the content minimum when the minimum is larger.
- **MUI 3.8 refuses a window whose minimum size is larger than the screen.** Pick the content by screen height before you create the window (UP-Demo: tier 0 under 400 lines, tier 1 under 700, else tier 2). Dispose of the objects that the tier does not use before the window exists (`demo_drop`).
- **Borderless root:** an `UP-Panel.mcc` with `UPA_Panel_Popup` TRUE and `UPA_Panel_SizeGrip` TRUE, and no Intuition gadgets. There is no close gadget, so make Esc quit. Ctrl-C quits from a shell.
- **Never set `MUIA_Window_Title` on a borderless window.** MUI 5 (seen with 5.0-20210831) still adds a title bar, but does not count it in the window height when the content sets that height. The root is then too small and the window stays blank. Show the title in your own title row.
- **Every failure shows a requester** that names the cause and the fix, then the program exits with rc 20. Use intuition `EasyRequest`, not `MUI_Request`: the program fails exactly when MUI is the problem. Rename the `IntuitionBase` symbol, because libnix opens the library at start and aborts when it is missing.
- When `MUIA_Window_Open` fails, print `_minwidth(root)` and `_minheight(root)`. A content minimum larger than the screen is the usual cause.

## Layout rules that cost us time

- **Plain groups need `MUIA_FillArea` FALSE**, or they paint over the UP-Panel face. The `box()` helper does this.
- **`MUIA_VertWeight` 0 keeps an object at its minimum height.** Use it on rows that must not grow, such as a card row above tabs.
- **In a horizontal group, MUI centres a child whose maximum height is smaller than the row.** To top-align such a child, put it in a vertical box that ends in `spacer()`: `box(FALSE, card, spacer(), ...)`.
- **The tallest child minimum sets the row height.** One tall child makes every card in the row tall, and the extra space shows as empty space in the shorter cards. Measure before you add a spacer.
- **UP-Panel** uses its own layout hook (`src/class/mui_aapanel_class.c`). Its min and max are the min and max of the inner group plus padding. It sets the spacing of nested plain groups.
- **Class minimum and maximum sizes:**
  - UP-Scroller is always vertical (no horizontal attribute). Its minimum height is about 80 rows and its maximum is `MUI_MAXMAX`. Do not put one in a short row on a 256-line screen; it alone makes the row 80+ rows high.
  - UP-Tabs: maximum height equals minimum height.
  - UP-Scrollgroup: minimum height comes from its virtgroup; maximum is `MUI_MAXMAX`.
- **Give the remaining height to one object that can grow** (the tab pages). Put each tab page in an UP-Scrollgroup, so a page taller than the space under the tabs stays reachable.

## Measure, do not guess

- Print the sizes after the window opens. Add a temporary `printf` of `_minheight(o)`, `_height(o)` and `_maxheight(o)` for each suspect object, right after `MUIA_Window_Open`. One run shows which child sets the row height.
- UP-Demo prints `[RECT] <class> x y w h` lines for every widget in HOLD mode (I685w). Rig checks read the widget boxes from these lines.

## Rig and wasabi workflow

- **Capture stdout:** `Run >NIL: RAM:UP-Demo >RAM:out HOLD`. With `Run >RAM:out RAM:UP-Demo`, only Run's `[CLI n]` line goes to the file.
- **Stdout is buffered until the program quits.** Quit with `wasabi kill` (sends Ctrl-C), then `wasabi get RAM:out <local>`. You cannot read the `[RECT]` lines while the window stays open for an eye check. Take the measurements first, then start the program again for the owner.
- **Deploy:** put the built MCCs in `MUI:Libs/mui` and `up-mcc.library` in `LIBS:`, then start the program again.
- `wasabi windows` reports window rows twice as large on a 640x256 screen (non-square pixels). Halve them before you compare them with MUI sizes.
- The rig idle watchdog stops a rig that has no activity. Commit your work before long reads, and keep the rig start command in a script so you can start the rig again quickly.
- Take one screenshot at the end, not one per change. Text output (`[RECT]`, the probe prints) answers most layout questions.
