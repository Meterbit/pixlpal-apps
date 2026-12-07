# Sharing your app

Once your app works on your own Pixlpal ([the developer guide](docs/GUIDE.md)), you can offer it to every Pixlpal
owner through this catalogue. Meterbit reviews each app, then builds it from your source code and signs it.

## What an app needs

- **Its source code:** `.c` files and nothing prebuilt. Meterbit builds the app itself, so what runs on Pixlpals is
  exactly the code that was reviewed.
- **`app.json`** with these fields:

  | Field | What to put | Example |
  |---|---|---|
  | `id` | A name only your app uses: a domain you own, reversed, then the app. Lower case. | `io.github.ana.moon-phase` |
  | `name` | What owners see (at most 39 bytes) | `Moon Phase` |
  | `version` | Numbers and dots | `1.0.0` |
  | `author` | You or your team (at most 31 bytes) | `Ana Silva` |
  | `api` | The Pixlpal App API version you wrote it for | `0.3` |
  | `category` | Where the phone lists it, beside the built-in apps of that category: `clocks`, `calendars`, `news`, `weather`, `sports`, `audio`, `kids`, `games`, `productivity`, `ai`, `notifications`, `markets`, `art`, `maker`, `home`, `learning`, `travel`, `faith`, `health`, `tools` or `other` (only under Installed on Pixlpal) | `art` |
  | `about` | One or two sentences on what it does (at most 300 characters) | `Tonight's moon, drawn to scale.` |

  Add `net`, the hosts it reaches, if it uses the internet: `["api.example.com"]`. Leave out `appID`: Meterbit gives
  the app its number.
- **`icon.png`:** square, 128 × 128 pixels is best (64 to 512 allowed), at most 32 KB. Pixlpal's own app icons are
  teal (`#008080`) line drawings on white, and that style fits the store best.
- **A folder named after the `id`:** `apps/io.github.ana.moon-phase/`.

## Submitting

1. Fork this repository and add your folder under `apps/`.
2. Run `python3 tools/publish.py check`. It builds every app and checks each one the way the review will. Fix
   anything it reports.
3. Open a pull request. Fill in the checklist in its description.
4. The automatic check runs the same command on GitHub. A reviewer then reads your code and tries the app on a
   Pixlpal.

You hear back through GitHub. Every comment, request for changes, approval and merge on your pull request reaches
you as a GitHub notification and an email. **Merged means your app is in the catalogue.** Meterbit then signs and
publishes it, usually the same day, and the pull request gets a comment saying so.

## Updating your app

Change the code, raise `version` in `app.json`, and open a pull request as before. A published version is never
changed: the check fails if the code changed but the version didn't. Each update is reviewed like a new app.
Pixlpals with your app see the update in the phone app's store.

## What the review looks for

An app is accepted if it:

- does what its name, `about` and icon say, and nothing hidden;
- works on a Pixlpal: it starts, responds to the knob, and doesn't freeze or crash;
- is something you have the right to share. Your own work, or work under a licence that allows it. Not a copy of
  someone else's game, characters, art or brand;
- is suitable for a device in homes and classrooms: no adult content, hate, harassment or gambling;
- doesn't imitate Pixlpal's system screens, or another app, to mislead owners;
- saves only what it needs, and uses the phone page only for the app itself;
- if it uses the internet: lists only the hosts it needs in `net`, sends them only what the app needs to work (no
  tracking or analytics), uses services whose terms allow it, and asks owners for their own API key rather than
  shipping one. An `"http://host"` needs a reason (the service has no https), and `"ownerNet"` an app whose purpose
  is reaching sites its owner chooses (feeds, monitors), which says plainly when a site isn't allowed yet.
- if it asks for a permission (`"permissions"`, [the guide](docs/GUIDE.md#permissions-the-microphone-and-the-owners-files)):
  needs it for what it does, says why in its `about`, and uses it only while it shows the result (a sound meter
  listens while it shows the level, not from the start). With `micRaw` or `userFiles`: it doesn't try to get what it
  hears or reads off Pixlpal some other way (hidden in its phone page's values, or in files it writes for another
  app), keeps recordings only where the owner can see them (its `Pixlpal Apps` folder), reads only the folders its
  purpose needs (a music player, the owner's music), and says in its `about` what it reads, records or writes.

Reviews are done by people and take time. Small, clear apps are reviewed fastest.

## The licence

Your app needs a `LICENSE` file in its folder, `apps/<your id>/LICENSE`, with the licence you choose for it. Any
licence is fine that lets Meterbit build, sign and offer your app through this catalogue, and lets others read its
source here: most open-source licences do (MIT, Apache-2.0, BSD, GPL, MPL...). `tools/publish.py check` asks for the
file.

By submitting, you confirm you have the right to share your app under that licence, and you allow Meterbit to build,
sign and distribute it to Pixlpal owners through this catalogue, and to withdraw it. You keep the copyright.

Third-party code in your app keeps its own licence: say what it is and where it came from in your folder's `LICENSE`
or a note beside it. Meterbit's own apps are under the [GNU LGPL version 3](apps/LICENSE.md) and the developer kit
under the [MIT licence](LICENSE) (see [LICENSING.md](LICENSING.md)).

## If something goes wrong after publishing

Anyone can [report an app](../../issues/new?template=report-an-app.md). If an app is harmful, or a version has a
serious bug, Meterbit withdraws it. Pixlpals then refuse to install or open the withdrawn version, and the store
offers the last good version if there is one. You'll be told on GitHub, and you can fix it and submit a new version.
