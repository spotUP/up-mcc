# Changelog

## v5.3.0 - 2026-12-26

- Every class, UP-MCC.mcp and up-mcc.library carry a new revision (5.3, UP-MCC.mcp 11.3), so that an installer comparing version and revision replaces the 5.2 files.
- Fixed: on a 256 colour AGA screen, masked pictures such as the Cut, Copy and Paste icons showed only 1 pixel row in 8. Pixmap, Rawimage, NBitmap and Thebar pictures are no longer drawn from interleaved bitmaps.
- Fixed: a window or panel has a 1-pixel edge on screens of 15 bits or more, as it already had on 16 to 256 colours. A window could run into a backdrop of the same grey.
- Fixed: the accent colour shows on screens of 8 colours or fewer. Accent, focus frames, pressed and selected faces were grey. This changes the look at rest on a 4 colour Workbench: controls in the hover colour, such as buttons on a card and popup bodies, are white and no longer blue, and tracks and lines are black and no longer blue. Screens of 16 colours or more look the same.
- Fixed: the line under the header rows of a list or tree no longer runs through the foot of the letters. A list with a title is taller by the missing rows where the font needs them (1 row with topaz 8).

## v5.2.0 - 2026-12-25

- New: UP-MCC runs on the 68000 and 68010 (A500, A600). The archive holds a 68000 build in drawer `000` and the 68020 build in drawer `020`, with the same file names and versions, and the installer picks the drawer for the processor. Up to 5.1.6 there was only the 68020 build, whose bit field and long multiply/divide instructions crash a 68000. Reported by creep for OpenMUI Extras.
- Every class, UP-MCC.mcp and up-mcc.library carry a new revision (5.2, UP-MCC.mcp 11.2), so that an installer comparing version and revision replaces the 5.1 files.
- Fixed: a window with a list no longer closes and reopens in a loop on a 256-line screen. The list's scroller asked for a minimum of 80 lines, which could push the window past the screen.
- Fixed: a square frame paints only its border. It was a solid box, which made a window black on a screen of 8 colours or fewer, and hid the colour of the active UP-Palette cell, of a focused UP-ColorField and the placeholder of an empty UP-Image at every depth.
- Fixed: a window or panel has a 1-pixel edge on screens of 16 to 256 colours, in the darkest colour of the screen that differs from its face. A borderless window could not be told from a Workbench of the same grey. Screens of 2 to 8 colours already had an edge; screens of 15 bits or more look the same as before.
- Picasso96API and cybergraphics are opened only on screens of 15 bits or more, so a palette screen on a 68000 does not enter Picasso96's 68020 code.

## v5.1.6 - 2026-12-21

- New: `UPA_Slider_Marks` and `UPA_Slider_MarkCount` put tick marks on an UP-Slider, for example the chapters on a seek bar. A slider without marks looks the same as before.

## v5.1.5 - 2026-12-21

- Icons in buttons and list rows follow the size of the font. They followed the height of the screen alone, so a small font on a large screen stood next to icons twice its size. The height of the controls is the same.
- Text on blue buttons is white. It was almost black in the Dark theme, because its off-white did not stand out enough. An accent colour too light for white text keeps dark text.
- The buttons of an UP-Thebar with images use the colours and the font of the theme. They took face, frame and label from the MUI settings, so the labels could be black on near-black. A selected button has an edge in the accent colour. The drag bar follows the theme too.
- UP-Balance and UP-NBalance have no frame around the line when a program opens them by name. A frame the program asks for still shows.
- A disabled UP-Thebar button has a dimmed picture and a dimmed label. MUI drew its own pattern over it, which hid the button. The same holds when the whole bar is disabled. A button enabled after that has its full colours again, and a selected button keeps its selected picture. A disabled UP-Text or UP-Image dims itself too.
- Centred text in UP-Text, UP-Thebar and buttons without an icon is in the middle. It stood too far to the left with a TrueType font.
- On MUI 5, disabled buttons, checkmarks, cycles, knobs, level meters, inputs, menus, numerics, pop strings, radios and sliders show only their own grey look. MUI drew its pattern over it as well.
- Inputs and lists in the Dark theme are a little lighter. They were almost black.
- A checked UP-Button with the Toggle role shows its checkmark. Without an icon from the program it was a plain blue box.
- A disabled UP-Button with the Toggle role still shows that it is checked: a grey box with the checkmark or icon, as UP-Checkmark does. It looked the same as an unchecked one.
- The buttons of an UP-Thebar keep their height when the label moves from above or below the picture to beside it, and with only the picture or only the label shown. They got lower. What shows is centred in that height.
- A list, a tree, an input or a text area that is active has no white line around it. MUI drew one. Inputs and text areas keep their own focus ring, a list shows its active row, and an UP-Thebar button with an image shows the keyboard focus in its edge.
- An UP-Button with the Toggle role and a caption is a button that shows its caption, blue while checked. It was an empty check square, as were the toggle buttons of an UP-Thebar without images.
- The heading of UP-Demo is whole when it opens one `CASE`. The left edge of its first letter was cut off.
- New: `UPA_Panel_Button` makes an UP-Panel a button that holds other objects.

## v5.1.4 - 2026-12-20

- The mouse wheel scrolls an UP-Scrollgroup when the pointer is over it. A list, a text or another scroll group inside it gets the wheel first, and the group around it when that one is at its end. This holds on OpenMUI too, which orders event handlers differently from MUI 5.
- A scroll group inside another one keeps its own position. It took over the position of the outer one, and could end up blank.
- `CASE 20` of UP-Demo opens on screens with 256 lines. Its codes are in a scroll group there.
- An UP-List without a scroller of its own can be scrolled away from its active row. It went back to that row every time it was drawn, so the wheel did nothing.
- UP-Floattext and UP-NFloattext stop at their last line when scrolled past the end. They jumped back to the first line, because the compiler left out a test; the Amiga build now turns that optimisation off.
- Esc closes a borderless window, and Tab moves on, when the window holds an UP-Field or an UP-Textarea that is not active. On MUI 5 the field changed how the whole window gets its keys, active or not, so the others never saw Esc. Esc closes the window with an active UP-Field too, because it is the Window Close key of MUI.
- `CASE 63` of UP-Demo shows a long UP-Floattext, a long UP-Textarea and a second scroll group in a scroll group.
- UP-Demo fits its window on a 640 pixel wide screen with square pixels when MUI uses a wide font. Library and Playback are on top of each other there, and the window is 80 % of the screen wide.
- The contents of an UP-Scrollgroup or UP-Virtgroup show when they are shorter than the space they get. They stayed blank, so the pages under the tabs of UP-Demo were empty on screens with 256 lines.
- Tab into an UP-Textarea only activates it. On OpenMUI the same key press also typed spaces at the cursor. An UP-HotkeyString no longer takes that Tab as its new hotkey. `CASE 61` of UP-Demo shows one.

## v5.1.3 - 2026-12-20

- Headings keep their shape on screens with tall pixels (640x256, 1280x512). They used the stock helvetica, which is drawn for square pixels and looked narrow there. They now stay in the MUI font, in bold, unless that font has a larger size that is also wider. Screens with square pixels (640x512 interlaced, graphics cards) show the same headings as before.
- UP-Demo opens on screens with square pixels that are too small for its side by side layout, such as 640x512 interlaced, and on 1024x900. It chose its layout by the height of the screen alone and then asked for more room than the screen has. It now looks at the width and the pixel shape too and stacks its cards in a scroll group where needed. `CASE 20` puts its small codes two by two on such screens.
- The package holds the two headers that `Demo/updemo.c` includes, so the example compiles from the package.

## v5.1.2 - 2026-12-20

- The UP-MCC page in MUI's and OpenMUI's preferences undoes your changes on Cancel. Before, MUI 5 kept them, because it saved the theme as soon as the page was left.
- Test on that page shows the colours and the corner radius in every open UP- program without saving them; Cancel brings the saved look back. The antialiased text checkbox shows its effect after Use or Save.
- A theme change while a program is open also recolours the panel, title row and window faces, and turning the theme off gives them MUI's window background back. Before, they kept the old colours until the window was opened again.
- On screens with up to 256 colours a theme change in an open program no longer gives hovered and pressed faces a foreign colour (purple or dark blue was seen). With 16 colours there are not enough free pens for a whole theme, so some shades can still differ from those of a fresh start.
- The size grip in the corner of a borderless window stays when the theme changes. Before, it vanished until the window was drawn again.
- Headings are no longer drawn in a stretched bitmap font. When the MUI font has no drawn size for a heading (topaz stops at 11), the heading uses the stock helvetica.
- Antialiased text is drawn only on screens that can show its shades. With 16 colours or fewer, or when the palette has too few free pens for the theme, the text uses the normal bitmap font. Before, the letter edges got the text colour and looked rough.
- Antialiased headings are no longer cut off at the right edge. A line wider than its place is drawn narrower.
- up-mcc.library reports version 5.1 when it is loaded. It reported 5.0 before.
- The page is narrower, so its own controls fit a 640 pixel wide screen. MUI 5's preferences window can still be wider than such a screen.
- UP-Demo: the CASE windows are no longer blank or cut off at the bottom on MUI 5. They have no title bar now.
- `UP_ThemeSetTokens(NULL, 0)` makes the UP- objects follow the MUI palette until the next `UP_ThemeReload`.
- Install-UP-MCC: long text strings are split into shorter ones.

## v5.1.1 - 2026-12-14

- UP-Text.mcc without MUIA_Text_SetMax measures the text it holds when the window opens, so a text set after creation but before the window opens is no longer 0 pixels wide. UP-Aboutbox.mcc and UP-Aboutpage.mcc no longer show MUI's "?" placeholder for unset fields and hide empty lines. UP-Demo CASE 51 sets its own version, copyright, author and description.

## v5.1.0 - 2026-12-14

- UP-Textinput.mcc and UP-Textinputscroll.mcc notify MUIA_Textinput_Contents once per set instead of twice (the child's echo of a programmatic set no longer notifies on top of the set itself). A set longer than MUIA_Textinput_MaxLen notifies the truncated string the field holds, not the string passed.
- New classes UP-Backgroundadjust.mcc (UP-Imageadjust with the type defaulting to background), UP-Frimagedisplay.mcc (UP-Framedisplay beside UP-Imagedisplay), UP-Popfrimage.mcc (UP-Popframe beside UP-Popimage, notifies both specs), UP-Imagespace.mcc (font-high square spacer) and UP-Screenspace.mcc (title-bar-high spacer). They take the public MUI 3.8 ids of their parts. UP-Demo CASE 54 prints a line per class. The package now holds ninety classes.
- New classes UP-Calendar.mcc (month grid, MUIA_Calendar_* ids), UP-Clock.mcc (digital clock, MUIA_Clock_* ids and MUIM_Clock_OffsetFromTime), UP-Colorring.mcc (hue ring that takes the MUIA_Coloradjust_* ids) and UP-Imagebrowser.mcc (drawer list beside an image preview). The package now holds seventy-seven classes. UP-Demo mode 52 creates all four and prints a line on each key notify.
- New classes UP-Textinput.mcc and UP-Textinputscroll.mcc (MUIA_Textinput_* ids over UP-Field and UP-Textarea), UP-Argstring.mcc (UP-Field alias) and UP-Calltips.mcc (borderless tip window with MUIM_Calltips_SetRectangle, ParentShow and ParentHide). The package now holds eighty-five classes. UP-Demo CASE 61 creates all four and prints the contents notifies and the tip state.
- New classes UP-Pubscreen.mcc (public screen description), UP-Pubscreenadjust.mcc (name, title and mode editor), UP-Pubscreenlist.mcc (open public screens, MUIA_Pubscreenlist_Selection), UP-Pubscreenpanel.mcc (that list with Refresh, To Front and Default) and UP-Screenmodepanel.mcc (mode list with the mode size and colours). The package now holds ninety-five classes. UP-Demo mode 55 creates all five and prints a line on each key notify.
- New classes UP-Rootgrp.mcc, UP-Winborder.mcc and UP-Slave.mcc (plain Group subclasses under the MUI 5 internal names), UP-Audiomixer.mcc (one UP-Slider per channel, UPA_Audiomixer_Volume notifies), UP-Audiocontrols.mcc (Play, Pause and Stop buttons, UPA_Audiocontrols_Command notifies), UP-Applist.mcc (running MUI applications) and UP-Cclist.mcc (commodity brokers). UP-Demo CASE 62 builds all seven. The package now holds one hundred and two classes.

## v5.0.0 - 2026-12-14

up-mcc.library is now version 5. Classes of this release need the version 5 library, so install the whole package together.

- The followed OpenMUI theme is now resolved per application. An app with its own OpenMUI theme no longer recolours every other app, and two such apps no longer flip each other's colours. An app's saved preferences win over the user theme.
- New library vector `UP_ThemeObjTokens` returns the token set an object uses (library version 5).
- Install-UP-MCC deletes the unused OpenMUI theme twins that older installers copied to `ENVARC:UP-MCC/OpenMUI`. `global.prefs.before-up` stays.
- Install-UP-MCC falls back to `SYS:` when `Work:` is missing.
- The demo's Enable Paste button sends `MUIV_TheBar_Attr_Disabled` to the TheBar.
- `Version` shows 5.0.0 for every class file and for up-mcc.library.

## v4.0.1 - 2026-12-14

Fixes for the look of the classes and for themes. No new classes and no API change; the ABI is now 3.

- Without a theme, faces no longer use the window background pen, so cards, fields and lists stay distinct from the window when the classes follow the MUI pens.
- Dark text and arrows on input fields are fixed; they stay readable on the pressed face and the accent.
- Input fields get their own face, distinct from the cards they sit on (ABI 3).
- A theme without a `gui.field` key now gets a field face derived from its own colours.
- Theme changes apply live: change `ENV:UP-MCC/theme` and open windows follow, with no reboot.
- An installed theme file always applies, Dark included, as the user's theme.
- The preferences page has an explicit "Follow MUI palette" choice next to the themes.
- `Version` shows 4.0.1 for every class file and for up-mcc.library.

## v4.0 - 2026-12-12

First GitHub release. The package holds 73 classes (UP-Button to UP-Aboutbox), the UP-MCC preferences class, up-mcc.library version 4, the Inter font, Dark and Light themes, programmer headers, AutoDoc files and the UP-Demo program with its source.

- Without an Up Rough theme the classes draw with the MUI pens. The installer no longer installs a theme as the active one; Dark and Light are copied and chosen in the preferences.
- The classes follow the OpenMUI theme. The installer and the preferences no longer write OpenMUI's `global.prefs`.
- New classes: Window, Application, Flexgroup, Iconimage, Qrcode, Graph, Busy, Hyperlink, HotkeyString, NBitmap, NFloattext, NBalance, NListview and Aboutbox, besides the NList, NListtree, Listtree, Thebar, Register and Title family.
- UP-List: new attribute UPA_List_PlainColumns draws every column in the normal text pen instead of the muted one.
- UP-List: dragging shows only the dragged row, a drop mark shows where it lands, and every row keeps its minimum height.
- Fix: UP-Crawling widens to its contents; UP-Title draws its tabs flat; TheBar buttons stay disabled while the bar is disabled.
- UP-Demo: every CASE has a title row with a close button, runs on a 640x256 screen, ends on Esc in borderless windows and waits on Ctrl-C.
- Installer: strings stay under the 250 character limit of the real Installer; the Inter bitmap font is copied only when the package holds it.
- Installer: when UP- classes from OpenMUI 1.0 or 1.1b3 are in `LIBS:MUI`, that drawer is the default, so the old classes are replaced and cannot hide the new ones.
- Package text: version 4.0, the repository URL https://github.com/spotUP/up-mcc and the class count 73 (the old text said sixty-four, fifty-five and version 1.0).
- Fix: `Version` shows 4.0 for every class file; it showed 1.0.
- Release build: pushing a tag `v*` builds `UP-MCC-<version>.lha` with its checksum and the readme and attaches them to the release.
