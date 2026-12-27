# Mowsie Relic · Android ARM64 test app

This source builds an Android Observer on C++ RelicIdentity, Core and
RelicHex through JNI. It installs as **Mowsie Relic** (`com.mowsie.app.relic`),
separate from the historical simulation (`com.mowsie.app`). Use disposable data.
There is no app password. Anyone with the unlocked phone can use this
profile. Android device verification guards **Crumbs** and **Recover** only;
it is not encryption of the underlying no-Secret Invoke. Profiles live in
no-backup storage, are removed on uninstall and are accessible to an
authorized debug host. Never use production Crumbs in this build.

- The black opening animation is a visual transition, not an app lock.
  The inset header stays above the workspace. Tap the active list tab to
  hide the whole workspace and reveal the crystal. Tap any tab to reopen.
- The header name and short address are display-only. Tap the left finder
  mark for **Prism**, then tap the name inside the projection to edit it.
  Drag your own QR to tint the Prism. Other public Facets show their type
  above the code and their name and public address below. Tap a rendered QR
  to copy its PNG and public reference. Tap the short address (8…8) on
  the projection to copy the full public key instead. Outside QR projections
  the address is display-only: tapping it invokes the surrounding card,
  including recipient selection and review. Compare full keys
  when identity matters; the short label is only a hint.
  Crumbs and Recover stack vertically on your Prism. Android Back closes
  the projection and returns to the previous view. The header Prism mark
  also toggles your own projection.
  Bright modules sit over dark glass; readers need inverted-code support.
- **Crumbs** and **Recover** replace the projection after phone verification.
  Tap the Prism mark or Back to restore the QR. Leaving the foreground closes
  the private view. Disconnect mirroring before copying Crumbs: neither the
  screenshot guard nor sensitive clipboard flag prevents clipboard sync or
  keyboard history. Timed clipboard clearance is best effort.
- Recover accepts 12 English Crumbs. Verify the proposed Arc before Select
  Prism. A matching local profile reopens with its files; a new profile
  restores **identity only**, not signing state, Worm access, Fields or Tails.
  Keep each test identity's Crumbs to switch back. Do not spend from two copies.
- Facet marks share the left column. The right column holds +. Tap the
  header + to scan or paste; the same upright + glows until you close it.
  Spawn, Genesis and Scale each use one tap target for both label and +.
  Review a regenerated `Mowsie:Name:Arc` or `Field:Name:Arc`, then Open in
  Prism to follow, or use Android Back to rescan. A label does not prove
  identity and a reference does not prove balance.
- The phone also displays and scans `Worm:Name:Arc`. This locator reveals
  the name and public routing address, not a Scale or any messages. A
  matching unblocked local Worm can be opened. An unknown Worm needs a
  separate Scale; scanning does not save it, subscribe, or grant access.
  Desktop Follow and typed Worm message Facets still use only Mowsie/Field.
- Tails is a bounded feed in local observation order. Tap a Tail to open
  its source. Only the main feed labels each type. Worm previews show
  content, not a prefix-based author claim. Quark previews show received
  (+) or sent (−) amounts from the receipt, not balance or settlement.
- Tap a row to open it, or its left mark for **Facet**. Pinned (filled),
  neutral (outline), then blocked (muted). Stacked controls switch
  between Pin/Unpin and Block/Unblock. Undoing a choice returns to the
  native retention policy, not deletion. The engine can retain a Field
  with local value. Only Scale gives access to a private Worm.
- Mowsies includes a Scribes toggle. Quarks lists Fields and exposes Genesis
  (name, currency or Salt, total supply). **Create Field** creates the Field and
  offers Genesis to the Shell when routed. There is no opt-in checkbox.
  Each Field has its own QR. Choose a recipient and amount, optionally add a
  54-byte memo, then tap **➤** once to send. Keyboard Enter never sends a Quark.
  Worms use Spawn and Scale. **Send Scale** still requires a separate review
  because it shares private Worm access, including retained messages.

### Composing on the phone

- Quarks lists the Field above your balance. Inside a Field, the currency
  replaces its name and the balance stays on the second line. Supply and
  amount editors group whole numbers as you type (maximum 4,294,967,295).
  Field history groups the Quark amount too, without changing digits in memos.
- The payment arrow sends immediately, without a second screen. Check the
  name, short address and grouped amount beside the memo before tapping.
  The full addresses, current balance and route are checked at send time.
  A missing route leaves the draft unsent. A remembered route is marked inline.
  A successful local send clears the draft; it does not prove receipt.
- The left-hand counter measures **UTF-8 bytes**. Names and currencies have
  16 bytes, a Quark memo 54, and a Worm text message 512 (not the size of
  the encrypted head). An oversized insertion is refused, not cut mid-character.
- The rightmost **+** in **Feed…** pastes text or a copied public Mowsie/Field
  into the draft, not directly into the Worm. A complete public reference
  becomes a Facet card. Tap it to review, **−** to remove, or the arrow to
  feed it. Use Scale separately to grant Worm access. No automatic follow.
  The top + remains the scanner. The lower + does not fetch image URIs.
- Worm and Field detail bubbles show the sender above the content; your own
  name and text are slightly dimmer. Quarks carry a sender key. Worm messages
  have an eight-byte sender hint, not a per-writer signature. A unique local
  contact or inviter match is shown by name; otherwise the hint is shown.
- Worm details show the current rolling set in local Tails arrival order
  where known. Offline feeds save locally. No delivery or global ordering
  guarantee.

### One public template, separate profiles

Gradle stages the same [public Invoke](../Invoke) that CMake places beside
the desktop executable. Edit that one file and rebuild both targets. The
APK carries a snapshot, not a live link. Never package a private profile.

The shared native loader seeds new profiles, including a newly recovered
identity. Existing profiles keep their own settings. Glass is saved per
profile as an RGB accent on release of the QR gesture. An older Android
installation imports its app-wide tint once for its active profile, if
that profile has no Glass color. The desktop preserves Glass and the
phone preserves Photons. This is not cross-device synchronization.

### Networking in this build

Opening or resuming a Prism automatically starts foreground UDP projection.
There is no Connect, Disconnect or Manage screen. Use test identities only:
the Relic announces its public Arc, requests interests, discovers peers and
can project Field evidence and encrypted Worm heads, including existing
local Worms. An endpoint is not a trust boundary. The phone is not a Scribe.
Leaving the foreground (onStop) or entering the private credential flow
pauses projection. Reopening does not retry a payment.

**Mowsies → Scribes** opens the shared Shell. Use + to choose a Scribe and
pin it in Prism, or − to release it without unpinning. Only nested cards
are inset; Facet and +/− targets stay aligned. Arrows set 1–10 seats.
Fresh profiles get the stock Chosen Scribes. Existing profiles can add
missing stock Scribes; pins predating [Shell] migrate once.

**Chosen** seats remain fixed. **Transient** seats fill automatically from
eligible live Scribes nearest 50% load. A released Scribe may immediately
return as Transient. **Exclude from Shell** prevents selection without
changing Prism Merit; **Allow in Shell** restores eligibility. A Prism
block overrides Shell. Both Chosen and Transient seats count toward the
target. **Last known** indicates projection continues without a live lease;
a live candidate can displace a silent Transient. Neither liveness nor local
admission proves receipt. Quark and Scale require a route. Only Scale has a review step.
Genesis offers new state when a route exists; it is not a queued broadcast.

The AutomaticShell CTest checks seven last-known targets, replacement,
resizing, exclusions and restart. StockInvoke checks both Observers,
multiple Scribes, upgrades and profile round trips. The Phone CTest runs disposable profiles against a loopback Scribe:
both QR types, owner-only private state, rename and Facet controls, disposable
Crumbs preview, profile separation, restart and return, Scale, Worm,
Field sync, rejected overlong memo, and recipient-side amount and Tail.
This is not an external device delivery or public-network test.

## Build the test app

Linux x86-64 host, Android Studio JBR, SDK platform 37.0, NDK 29.0.14206865,
CMake 3.31.6, curl, Perl, make and a shell. From this directory set ANDROID_HOME
to the SDK, then run:

```sh
./native-deps.sh
./gradlew :app:assembleDebug
```

The script verifies pinned OpenSSL and libsodium archives before building them.
Run it before syncing in Studio. Both steps use `~/.cache/mowsie-android` unless
MOWSIE_ANDROID_BUILD overrides it. Use a separate build directory per checkout.
The APK is under `app/outputs/apk/debug/app-debug.apk` there. For desktop tests
configure the top-level CMake project with BUILD_TESTING enabled, build Phone,
then run `ctest -R '^Phone$'` in the build directory.

## Historical Android demo · MowsieDEMO.apk

The remaining notes describe only the preserved binary and earlier Kotlin
prototype, not the current launcher or build instructions.

This Kotlin project is separate from [Mowsie’s C++ Observer](../README.md).
Its APK has the historical Android version name `1.0`. It does **not** speak
the C++ network protocol. Do not import a real identity or reuse recovery words.

[Existing demo APK](MowsieDEMO.apk) · [Kotlin sources](app/src/main/java/com/mowsie/app/)

APK Observer is a native Android prototype of an identity and Field-based value interface. Its custom interface uses a crystal, Ω shutter, floating orbs, and a scrollable Cache activity chamber.

**Current status:** Interactive demonstration. Field balances, Peers, Lanterns, and activity records are fictional presentation data. The Scan → Confirm → Message → Send → Sent flow is simulated. **No Salt is transferred, no transaction is signed or broadcast, and a Sent result is not proof of delivery or admission.**

## Features

- Local identity generation and 12-word BIP39 recovery, with an Ed25519 public identity derived using a provisional Mowsie path.
- A local Secret gate for casual access control, with Android Keystore-backed encryption of stored identity material. It is not a hardened password vault.
- Public-identity QR display, customizable colors and image copying.
- Live QR recognition through the camera, plus clipboard QR-image recognition.
- Interactive transfer walkthrough with amount slider, optional message, and persistent **Sent ✓** review.
- Scrollable example Fields, Peers, Lanterns, and transaction histories.
- Custom shutter and crystal interface, including the sealed landscape view.

## Historical V88 build (archived source only)

1. Open `APK-Observer/` (the directory containing `settings.gradle.kts`), not the repository root.
2. Allow Android Studio to sync Gradle and install the required Android SDK components.
3. Build and install the `app` module on an Android device (Android 7.0 / API 24 or newer).
4. Grant camera permission when using **Scan**. To try the walkthrough, show your own Mowsie QR on another screen and scan it with your phone.

The Gradle wrapper is included. The existing APK is preserved as published; it has not been rebuilt as part of the C++ update.

## Source map

| File | Responsibility |
| --- | --- |
| `ControlPanel.kt` | Activity entry point and component coordination |
| `Lock.kt`, `DoorSurfaces.kt` | Physical shutter, tabs, landscape seal and surfaces |
| `Crystal.kt`, `Orbs.kt` | Crystal and orb visuals/animations |
| `Chamber.kt`, `Cache.kt`, `CacheActivity.kt` | Chamber navigation and activity display |
| `Scan.kt`, `ScanProtocol.kt`, `Transfer.kt` | QR recognition and simulated transfer UI |
| `GenesisStore.kt`, `MowsieIdentity.kt`, `GenesisWords.kt` | Local identity storage, derivation and recovery helpers |
| `Settings.kt` | Appearance, Secret and Recovery UI; Stasis is not yet implemented |
| `PulpData.kt` | **Synthetic UI data only**; not authorized balances or network state |

Editable vector source artwork is in `Artwork/`. Android raster resources are under `app/src/main/res/`.

## Development boundaries

The current identity format and derivation path are provisional, not a production currency protocol. A scanned Mowsie-format public key identifies a payload's structure, not cryptographic proof that its claimed owner controls the key. Real evidence admission, transfers, synchronization, and the Soulcrum engine are not included in this UI prototype.

## License

Mowsie is licensed under the [Apache License, Version 2.0](../LICENSE).
