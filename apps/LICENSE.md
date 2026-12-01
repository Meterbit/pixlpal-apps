# Licence of Meterbit's Pixlpal L2 apps

Copyright (c) 2026 Meterbit Cybernetics Ltd (https://github.com/Meterbit)

The apps by Meterbit in this folder (`apps/`: every app whose `app.json` gives `"author": "Meterbit Cyb"`), and the
packages built from them in `catalogue/packages/`, are free software: you can redistribute them and/or modify them
under the terms of the **GNU Lesser General Public License, version 3**, as published by the Free Software
Foundation ([COPYING.LESSER](COPYING.LESSER), which builds on the GNU General Public License version 3 in
[COPYING](COPYING)).

They are distributed in the hope that they will be useful, but WITHOUT ANY WARRANTY; without even the implied
warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License for more
details.

This licence does not cover:

- an app folder with its own `LICENSE` file: that app is under that licence (apps by other developers);
- third-party code inside an app, which keeps its own licence (listed in [THIRD_PARTY.md](THIRD_PARTY.md));
- the developer kit (`sdk/`, `tools/`, `examples/`, `docs/`), including the compat kit the apps build with, which is
  under the MIT licence in the root [LICENSE](../LICENSE).

**Source and installing your own version.** Each app's complete source is its folder here, and it builds with the
developer kit (`python3 tools/build.py apps/<id>`; see [docs/GUIDE.md](../docs/GUIDE.md)). Pixlpal opens only
packages Meterbit has signed, except in Developer Mode, which every Pixlpal has: turn it on in the phone app and
install your own build of any of these apps, changed or not, as the guide explains.

Copies of these apps obtained before 1 December 2026, when they were under the MIT licence, stay under the MIT licence.
