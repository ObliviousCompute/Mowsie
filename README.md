# Mowsie

Mowsie is an experimental peer-to-peer application for exchanging messages
and test value. Each peer maintains its own state and evaluates the evidence
it receives. No central server decides which transfers a peer accepts.

| Start here | What it does |
| --- | --- |
| **[C++ Observer](Observer/) · 0.4.5** | The active Linux implementation. Build from this repository’s root to run the terminal interface and [Relic](Relic/) engine. |
| **[APK Observer](APK-Observer/) · Android demo** | A separate Kotlin interface prototype. Its transfers are simulated. It does **not** connect to C++ peers. |

The Android package’s `1.0` is its own historical version label, not a Mowsie
network release. Do not share identities, profiles or recovery words between
these implementations.

**Use a fresh profile and test data only.** This is research software, not a
wallet for real funds. A fresh profile contacts **MrScuttleButtons**, a live
Scribe listed in [Invoke](Invoke), for initial discovery. The default build
starts the real Observer, with no demo peers or generated activity.

## Build and test on Linux

Use a C++20 compiler, CMake 3.20 or newer, OpenSSL 3 (Crypto), and libsodium.
Install the development headers as well as the libraries. GTK 4 and pkg-config
are optional for the desktop clipboard helper.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./Mowsie.sh --help
```

To run the regression tests, configure with `-DBUILD_TESTING=ON`, build,
then run `ctest --test-dir build --output-on-failure`.

## Run C++ Observer

Run `./Mowsie.sh` for normal discovery. For a disposable loopback-only
session without a public seed, use a new profile directory outside the checkout:

```sh
export XDG_CONFIG_HOME="$(mktemp -d)"
MOWSIE_INVOKE="" ./Mowsie.sh --bind 127.0.0.1 --listen 42424
```

This directory is temporary. Keep it private and do not rely on it for persistent storage. Without an override,
profiles normally live in `~/.config/Observer`. A fresh start creates
`Mowsie.invoke` there. A legacy installation keeps its existing configuration.
A zero relay limit means unlimited. Without `--bind`, Observer
listens on all IPv4 interfaces.

On the top row, use **Left/Right** to select Prism, Relic, or Focus. With
**Relic** selected, **Enter** opens Trace. It shows local traffic, peer
endpoints, and relay rates. **Esc** backs out. Keep Trace output private.

**Runes** highlights the glyph just after the insertion point. A space or
the end of the line shows a blue **…** without adding anything to the draft.
In `Hello…World`, Right restores the space and highlights the W.
Click a displayed glyph to insert after it, or just before the first glyph
to insert at the start. Wide pictures are one edit; commas never become
digits. This also works while Charms is open, in Genesis, in name editors
and on the number line of an open Trace editor (Enter still saves).
Grouping commas are not editable stops. Backspace erases
the preceding character, Delete erases the following one. Secrets stay masked.
On Relic, first focus the identity box, then click it again or press Enter to
toggle Scribe. In Prism, clicking the lower input dismisses a catalog preview
and resumes the committed Worm, Field or root draft. It does not send, change
the recipient, or perform Align.

**Align** returns to Recent Tails without changing any pin or block. At
the root, the same button becomes **Merit**. Activate it again to manage
the roster. Select a row, then click again or press **Enter** to cycle
unpinned → pinned → blocked → unpinned. Exit Merit with Align or **Esc**.

A blocked Worm stays readable and its countdown continues. It neither
publishes nor accepts updates while blocked. Its Scale, frozen head and
bounded local Tails keep their normal lifetimes. To resume the frozen head
with a portable Invoke, keep its matching Glyph file. Blocked views and
entries from blocked authors use slots 3 and 4, including in Recent Tails.

**Purge** and **😊**: click once to focus, then click again or press
**Enter** to act. There is no double-click timer. Message and Salt take
input immediately. Purge acts on the selected Field, never on a Worm.

**Charms**: use the bordered **😊** button or press **Ctrl+E** in the
composer. The pictures replace Tails, not your draft. The button and grid
have blue borders together while browsing. After insertion only the text
bar has the blue focus border.
Click a picture to select it and click again (no timer) or press **Enter**
in the grid to insert at the text cursor. After insertion you can type
immediately. The grid stays open: press **Up** to return to the same picture,
then **Enter** to insert it again. In the grid, use arrows, Shift+Up/Down
for pages, or scroll. **Tab** switches focus; the blue border follows it.
Enter in the composer retains its normal submit action. **Esc**, **Ctrl+E**
or **😊** restores Tails.

Charms flows in Unicode category order, without headers, gaps or page breaks.
**0** jumps to smileys, **1** to hearts and emotions within that same group.
**2–8** jump to people/body, animals/nature, food/drink, travel/places,
activities, objects and symbols. 🔮 stays
between 🎱 and 🪄 in Activities. Only the 1,166 native two-column pictures
that fit both terminal layers are offered. No flags, word labels or split
emoji enter the picker. The full Unicode 18 catalogue stays available
for pasted and received messages, with safe display previews. Limits
remain 54 bytes in a Field and 512 in a Worm.
[Unicode data license](Observer/Lens/Charms/UNICODE-LICENSE.txt).

**Prism roster:** Your name comes first and is bold in either role. Mowsies
and Scribes each list pinned, then unpinned, then blocked peers, sorted
alphabetically within each tier. Worms and Fields keep their own ordering.
The **•** beside a name uses slot 4; the marker and name turn the focus
color (slot 10) together. An aligned destination keeps its arrow. Merit
uses that same left-hand position for ✓ pinned, • unpinned or x blocked.
Pinned names are bold in both views across Mowsies, Scribes, Worms and Fields.

**Scribe colors:** Your Scribe and pinned Scribes use their bold public Arc
hue. Unpinned peers use plain purple (slot 2); blocked peers use muted
purple (slot 4) in Prism and are omitted from Shell. The pin flash shows
the new state before focus returns. The first public Arc byte selects a
hue, not a unique identifier. Tails keep their usual palette. The mirrored
CPU history fades from slot 8 at the center to slot 9 at both edges.
Each new smoothed CPU reading advances the trace by one dot on both sides.
The displayed percentage and sampling cadence are unchanged.
Shell names have no marker. Odd widths center under the l of Relic; even
widths center half a cell to its right. Click to focus and click again or
press Enter to pin or unpin.

On first launch, Conjure reads the public `Invoke` template next to the
executable. The launcher uses the copy next to the script. A named Scribe
entry supplies a public Arc and UDP endpoint, not a guarantee of availability
or authority over the Field. Existing profiles keep their own choices.

To use a different network, copy `Invoke` to `Invoke.local`, replace the
entry under `[Scribes]` and set `MOWSIE_INVOKE` to the full path **before
creating the profile**. Set `MOWSIE_INVOKE=""` to skip the template. Use a
reachable bind address for real peers. Never share a private profile or
recovery words.

## Timing in the Linux Observer

The wire origin is 2025-11-21 00:00:00 UTC. One Birth interval is 65,536
seconds. All 65,536 intervals together span 4,294,967,296 seconds. The
four-byte wire tick still counts whole seconds from the same origin. It
rejects times outside that span rather than wrapping. The origin is a
coordinate, not a synchronized execution schedule.

Local deadlines use a monotonic clock. [Hex/Hex.hpp](Relic/Inlay/Hex/Hex.hpp)
defines Flux stages 0–9 as 65,536 seconds divided by powers of ten.
Previously independent periods were mapped to the nearest step by ratio
(rounding the decimal exponent). The nominal intervals are exact down
to nanoseconds; OS wakeups and actual disk completion may happen later.

| Period | Uses |
| --- | --- |
| 655.36 s | Transient Facets and Scales |
| 65.536 s | Glyph checkpoint (Flux 3), discovery and reachability |
| 6.5536 s | Legacy Stasis throttle, ranking and Trace reports |
| 655.36 ms | Focus verdict flash (Flux 5), assembly timeout, relay measurement window |
| 65.536 ms | Default terminal polling, meter sampling and Escape recognition |
| 6.5536 ms | Relay sample grouping and explicit display-cap polling |
| 65.536 µs | Requested gap between outgoing fragments |

Worm refresh randomly chooses 6.5536 or 65.536 seconds, not an arbitrary
delay in between. The relay limit and meters still use bytes per second.
User-supplied `--fps` is a display cap; terminal input and UDP arrivals
can wake the application immediately.

## Portable Prism (Linux 0.4.5)

Prism is the live state in memory. Use a directory you own with mode 0700.
First launch asks for a secret and confirmation. Both can be blank.
Every subsequent launch shows Secret. Press Enter with the current value.
To add, change or remove a secret, use **q → Right → Reset Secret** and
confirm the new value. Secrets are limited to 32 bytes.

**Without a secret, anyone with a copy of the Invoke can use that identity.**
The file format still seals the contents, but the file itself is sufficient
to open them. Rely on device access controls and protect backups accordingly.
Existing password-protected profiles do not change automatically.

```sh
mkdir -m 700 "$HOME/Mowsie-private"
./Mowsie.sh --create "$HOME/Mowsie-private/Lola.invoke"
# To reopen it:
./Mowsie.sh --invoke "$HOME/Mowsie-private/Lola.invoke"
```

- **12 Crumbs** are the ordered recovery words. The English BIP-39 word
  list is in [Crumbs.inc](Relic/Inlay/Hex/Crumbs.inc). Recovering the signing
  identity alone does not recover settings, private Scales, local Tails,
  a verified balance or the last signed Continuum. Keep the words private.
- **Lola.invoke** holds encrypted recovery entropy, settings, names, interests,
  pin/block choices, Scribe coordinates, private Scales and Field slots. These
  changes do not wait for a Glyph checkpoint. Before a locally signed Quark
  can leave custody, Invoke records its Field and signer and the 66-byte
  Continuum (Parent, Child, Cusp), not a Quark or a balance. The file is
  private and distinct from the public bootstrap template `Invoke`.
- **Lola.glyph** holds the matching encrypted retained Singularities, Worm
  heads and bounded Tails. It is optional and created on the first content
  checkpoint. The first pending change starts **Flux 3 (65.536 s)**. Later
  changes do not restart the timer. Detach and clean exit also checkpoint.
  If the process dies first, pending content may be lost.

Both files use authenticated batches. Normal writes append changed records
and references to unchanged rows, not a second copy of the whole image.
A changed Singularity is one record. Idle checks do not rewrite the files.
Occasional compaction replaces the image to bound growth. A partial last
append after a good checkpoint can be discarded; a bad authentication tag
or a mismatched companion stops loading. The live Glyph limit is 128 MiB.

### Sync and Purge

Opening a Field requests state from reachable peers. When the local copy is
missing or behind the saved Continuum, **Sync pending** replaces the balance
and spending waits. Ordinary Sync checks your own signed transition, not
whether every other String or balance stayed the same. In Focus a rejected
or deferred complete snapshot flashes the warning color; an admitted change
flashes primary. A rejection alone does not mean nobody saw a transfer.

**Purge** explicitly requests a replacement. An eligible admitted Singularity
lets an unfrozen signer start a zero-Salt root at the next multiple of ten
above the highest applicable Cusp (88 → 90, 96 → 100, 100 → 110).
It never invents a balance, clears a freeze or wraps the counter. Without
suitable evidence it stays pending; it does not confirm a previous transfer.
Bias is a captured local Singularity fingerprint; Base is a Quark’s signed
Salt floor. These names do not change the packet layout.

### Moving or upgrading

Exit the old Observer fully (**not** Detach). Legacy profiles can still be
opened. To make a new offline copy use the applicable command below, with
an unused destination. Migration retains the original secret choice. Export
asks for an optional secret (Enter for none). Neither switches a running worker.

```sh
# From a named .inv and its optional .stasis:
./Mowsie.sh --migrate "$HOME/Mowsie-private/Old.inv" "$HOME/Mowsie-private/New.invoke"
# OR from the legacy Observer configuration directory:
./Mowsie.sh --export "$HOME/Mowsie-private/New.invoke"
```

Back up both files together, privately (0600). Copying only Invoke is
possible, but peers may not have the missing data. Never run two copies
of a signing identity. The files are committed individually, not as one
atomic pair. Pairing checks lineage, not freshness: don't mix snapshots or
restore an older Invoke as proof of the latest state. The hidden session
directory is local. If several named Invokes are present, choose one with
`--invoke`. A legacy configuration named `Invoke` still takes precedence.

## Source map

| Directory | Responsibility |
| --- | --- |
| [Observer](Observer/) | C++ terminal interface, session and controls |
| [Relic/Shell](Relic/Shell/) | UDP, routing, reassembly and the Prism peer view |
| [Relic/Inlay](Relic/Inlay/) | Local identity, storage and lifecycle |
| [Relic/Core](Relic/Core/) | Field state, validation and economic transitions |
| [Tests](Tests/) | Linux regression checks |
| [APK-Observer](APK-Observer/) | Standalone Kotlin prototype, Gradle project, artwork and demo APK |

## License

Mowsie is licensed under the [Apache License, Version 2.0](LICENSE).
See [third-party notices](THIRD_PARTY.md) for the bundled English word list.
