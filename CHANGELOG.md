# Changelog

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
