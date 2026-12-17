# Licensing

This repository is for the Pixlpal L2 and holds two kinds of work, under two licences. (The Pixlpal M1's projects
keep their own open-source licences.)

| What | Where | Licence |
|---|---|---|
| The developer kit: the App API header, the compat kit, the build and packaging tools, the examples, the LED Matrix scripts, the guide | `sdk/`, `tools/`, `examples/`, `led-matrix/`, `docs/` | [MIT](LICENSE) |
| Meterbit's apps and the packages built from them | `apps/` (apps by `"Meterbit Cyb"`), `catalogue/packages/` | [GNU LGPL version 3](apps/LICENSE.md) |
| Apps by other developers | `apps/<id>/` with its own `LICENSE` | The licence in that folder |
| Third-party code inside apps | listed in [apps/THIRD_PARTY.md](apps/THIRD_PARTY.md) | Its own |

**What this means.** You may use the developer kit for anything, including your own apps, commercial or not.
Meterbit's apps are free software: read them, build them, change them, run them and share them, commercially too.
If you share an app, changed or not, you share its source under the same licence (LGPL version 3), with its notices,
and let the people you give it to install their own changed version. Copies of Meterbit's apps obtained before
1 December 2026 stay under the MIT licence they had then.

The names Pixlpal and Meterbit are not licensed by either licence.
