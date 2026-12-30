# GT4 Showroom

<img src="previews/preview.gif"
     alt="Vehicle Selection"
     width="650">

Gran Turismo 4 inspired vehicle showroom and spawner for classic GTA San Andreas.

[![Video Demonstration](https://img.youtube.com/vi/VIDEO_ID/hqdefault.jpg)](https://youtu.be/VnShAfq8FDI)

[Major updates](CHANGELOG.md)

## Features

- Animated 3D showroom with installed and add-on vehicles, full paint names and native livery texture previews.
- Persistent Favorites, country filtering, and name, class, top speed or model ID sorting from the right-click sidebar.
- Unified Cinematic inspection with orbit/zoom, optional rotation, hotspots, studio settings, separate floor/vehicle reflection quality, Photo Lab and customization access.
- Model name/ID search, configurable exclusions and country badges.
- Keyboard, mouse and controller navigation, including an on-screen search keyboard.

## Requirements

- Classic **GTA San Andreas PC 1.0 US, 32-bit**, using a supported Hoodlum/Compact-compatible executable.
- Windows with working **Direct3D 9, DirectSound and Windows Imaging Component** support. The Windows system libraries used for PNG decoding are not separately bundled.
- A working **32-bit ASI loader**. Keep your existing working loader; do not install duplicate loaders for this mod.
- The **complete `install/` contents**, with the ASI, INI and `GT4Showroom` assets together. Mod Loader is recommended for managing this folder.
- For the PS2/controller route: **GInput SA 1.11**, configured correctly, plus a working controller/PS2 adapter and its compatible Windows driver. GInput is external and is not bundled. Keyboard/mouse use does not require it.
- For add-on vehicles: their correctly registered models, textures and any loader/limit-adjuster configuration they already require.
- **VehFuncs and IVF are optional**; install them when the particular vehicle requires their features. They are not included in this package.

**CLEO and MoonLoader are NOT REQUIRED**.

No font installation or build toolchain is needed to play. Mobile, Definitive Edition and unverified executable editions are unsupported.

## Controls

### Keyboard
| Input | Action |
| --- | --- |
| F4 | Open/close showroom ; configurable in the INI, on foot outside cutscenes |
| Left/Right or mouse wheel | Browse vehicles, colors or liveries |
| Enter / Space | Vehicle → color → livery when available → spawn |
| Backspace | Return one selection step; exit from the vehicle list |
| Right mouse / Menu key | Open the sorting, country, Favorites and Cinematic sidebar |
| Up / Down | Add / remove the selected favorite |
| F | Toggle Favorites / All Cars |
| Backtick | Search an ID or internal/display model name |
| GTSPAWN | Type outside search to reload settings |

Right mouse opens the sidebar and never substitutes for Backspace. The pointer eases toward the highlighted control after keyboard, wheel or controller navigation, including prize/search/sidebar controls. Mouse movement takes control back; leaving the mouse idle does not start a timed snap-back. The lower vehicle scrollbar can also be dragged.

### Photo Lab keyboard and mouse

| Input | Action |
| --- | --- |
| RMB drag | Orbit/look around the vehicle |
| Shift + RMB drag | Pan in the camera's screen plane |
| W / A / S / D | Pan camera up / left / down / right, relative to the current view |
| Mouse wheel | Zoom |
| + / - on the main keyboard | Increase / decrease FOV |
| Q / E | Roll left / right |
| Arrow keys | Navigate rows; Left/Right adjust the focused value |
| Enter | Select a control or activate the focused hotspot |
| Space | Take an image |
| Short RMB click | Open/leave Visuals |
| Backspace | Leave Visuals first; otherwise return to Cinematic |
| R | Reset the photo camera |
| H | Hide/show UI; composition ratio bars remain |
| I | Information |
| Drag either panel's title bar | Move that panel |
| Tab / Shift + Tab, with Hotspots On | Next / previous supported hotspot |
| Click a hotspot | Open/close its supported panel |
| Drag a front-wheel hotspot; Left/Right while it is focused | Steer supported wheels |
| T, with Hotspots On | Open/close supported vehicle panels |

Hotspots is the last Visuals row and starts Off for each Photo Lab visit. Click outside the panels or leave Visuals to use the camera/hotspots. Camera controls continue to respect their limits. Photo Lab changes to Animation and Rotation carry back to Cinematic only when those controls were changed there; other photo visuals remain temporary and do not change the main showroom or settings.ini.

See [the complete Photo Lab control reference](install/PHOTO_LAB_CONTROLS.txt), including controller equivalents.

### Controller
| Input | Action |
| --- | --- |
| Select | Open/close showroom |
| Select (while the showroom is open) | Open / close the sidebar |
| D-pad Left / Right or left stick | Browse vehicles, colors or liveries |
| D-pad or left stick | Select a sidebar row / filter / extra |
| D-pad Right or Cross; highlighting a category already reveals its pane | Enter the next sidebar pane |
| D-pad Left or Circle | Return to the previous sidebar pane |
| Confirm a vehicle / color / livery; spawn | Cross |
| Circle (leave Favorites or Cinematic first if active) | Return one selection step; leave the showroom |
| Square or D-pad Up | Add the selected vehicle to Favorites |
| D-pad Down | Remove the selected favorite |
| Triangle | Open Favorites / return to All Cars |
| L3 (press the left stick) | Open / close model search |
| D-pad or left stick | Move around the search keyboard |
| Cross | Type the highlighted search key |
| Square / DEL + Cross | Delete the last search character |
| Circle / L3 ? CLOSE + Cross | Close search without submitting |
| Cross | Pause / resume the Cinematic car rotation |
| R2 / L2; R1 / L1 | Zoom in / out in Cinematic |

## Configuration

- `GT4Showroom.ini`: opening key, volumes, zoom, exclusions, country assignments, logo switches, shadows, license-failure presentation and bonus options. Reopen the showroom, type `GTSPAWN` outside search or choose **Reload settings** in the sidebar to reload. Reloading is deferred while a license result is active.
- `[VanillaCountries]`: move an internal model name to another country, or remove it for a white badge. These assignments are independent of exclusions and `[Countries]`.
- `[Countries]`: add-on model IDs or names; an unassigned add-on has a white badge.
- `[Logos] Car=0` and `Manufacturer=0`: independent switches, both off by default. Put `car.png` and/or `brand.png` in `logos/<internal model name>/`. Each missing/invalid image falls back to its own text. All 212 vanilla folders are provided, including non-car vehicles; `cheetah` contains the sample images.
- `[SecretUnlocks]`: `Model`, `EnableModkit`, `EnablePaintjob` and `EnableAbilities` configure SURPRIZEME. Eligible vehicles must be visible and installed; tuning/paintjobs must exist for that vehicle. Each enabled reward gets one random heavy-ramming or bullet/explosion-proof ability.
- `GT4Showroom/settings/vehicles.ini`: optional display metadata and paint names. `favorites.ini` stores personal Favorites and ordering; it is not replaced by a fresh personal Favorites file.

In Cinematic, Space or clicking the car toggles rotation; drag the car to orbit and use the wheel to zoom. Backspace returns. Enter `ENTHUSIA` in either model search to toggle the alternate preview; leaving the showroom resets it. `GT4` restores the normal preview. `SURPRIZEME` grants the configured bonus vehicle where rewards are allowed. `FIVEO` unlocks Hot Pursuit and `WAINKME` unlocks Pearl Lavender; their unlock entries appear in `GT4Showroom/settings/settings.ini` only after activation.

Sort By opens a Settings panel with Model ID, Model Name and Top Speed dropdowns. One ascending/descending criterion is active at a time; the initial choice is Model ID Ascending. Category lists show only classes and registered countries with available vehicles. Empty classes/countries and unregistered custom slots stay hidden; partial selections show a numeric Enabled count for the visible options. These choices persist in settings.ini.


## Editable tracks and Prologue navigation assets

Showroom audio uses `GT4Showroom/audio/track-1.wav` through `track-28.wav`. Tracks 1�8 are supplied; slots 9�28 accept custom PCM WAV tracks. Only existing files appear in Music choices, labeled Track N. Missing or out-of-range INI selections fall back to Track 1. Keyboard music stays in settings.ini [Main]; dealerships keep their separate Music entries in GT4Showroom.ini.

The editable `icons.txd` textures `prologue-arrow-left` and `prologue-arrow-right` supply the Prologue thumbnail navigation arrows; `prologue-dot` supplies its gray/orange browsing indicators. The renderer controls tint, flickering and movement. Existing icon textures are preserved; no additional loose PNG folder is needed.


## Vehicle variants

`GT4Showroom/settings/variants.ini` maps a base vehicle section to a comma-separated `Variant=` list. Both the section and each value accept a model ID or model name. Example: `[sabre]` with `Variant=sabretur`. The original model is always the first choice. Configured variant models are hidden from normal browsing and searches; globally excluded models remain unavailable. Missing models are skipped. With no available variants, selection proceeds directly to Colors as before.

Variants precede Colors in both styles. Use left/right, mouse wheel or the side arrows, then RETURN to continue. Backspace from Colors returns to Variants; returning to main browsing restores the base vehicle. Each variant uses its own paints, liveries, extras and purchase price. A variant marked `ignore` in vehicle data inherits its base class. Existing valid classes remain unchanged.


### Editable settings and purchase prices

Asset-folder INIs are stored in `GT4Showroom/settings/`: `settings.ini`, `variants.ini`, personal `favorites.ini` when populated, and `prize-vanilla.ini` and `prize-addon.ini`. Optional `vehicles.ini` metadata also belongs there. The main `GT4Showroom.ini` stays beside the ASI. On upgrade, old asset-root INIs are moved automatically; an existing destination retains its values and receives missing keys. Empty Favorites files are not generated.

`prize-vanilla.ini` and `prize-addon.ini` overrides dealership purchase prices in whole US dollars. A section accepts the native model name or installed numeric model ID. Example: `[cheetah]` with `Prize=208,400`. Within each file, a matching numeric-ID section takes priority over a name section. Valid add-on-file overrides take priority over the vanilla file. The supplied add-on file is empty. Negative, malformed or overflowing amounts are ignored. Missing overrides use the existing native handling price, including add-on vehicles. Reopen the showroom after editing. Display, invoice and payment all use the selected vehicle's resolved price. Keyboard and Wang Cars free spawning remain free.

The supplied 212 original-model entries are editable estimates in 1992-era US dollars, inspired by comparable real vehicles and period price anchors. Fictional hybrids, used classics, prototypes and special equipment do not have a single exact real-world retail price; their values are explicitly estimates. Installed replacements may use the original model name while depicting a different vehicle, so adjust their entries as appropriate.

Photo Lab remembers its own FOV, zoom, roll, orbit, pan and ratio for the current inspection session. Returning to Cinematic restores Cinematic's own camera framing. Reopening Photo Lab restores the saved photo setup; a short RMB click only changes panel focus and does not orbit the camera.

Roll rotates the complete Photo Lab scene, including the backdrop and floor. Photo camera changes remain separate from Cinematic.

Category dropdowns begin with an All Classes or All Countries checkbox and a separator. Select it to enable every category at once; individual options remain limited to populated classes and registered countries with vehicles.

Keyboard and dealership exits fade showroom music out over approximately half a second. The closing sound plays independently of the scene fade so its tail remains uninterrupted.

Thumbnail capture continues when a full private selected preview remains cached after native model streaming unloads it. Cold captures and full-resolution upgrades retain selected-model priority. Native livery captures and customization discovery request unloaded models before using native vehicle data.

Monster trucks use wider framing. BF Injection, Bandito, Kart and RC Bandit use the compact utility framing envelope.

Two-door passenger cars use a slightly wider browsing fit, identified from captured front-door geometry without rear doors. Cargo, van, monster and open utility framing profiles remain separate.

Keyboard showroom spawning is available during missions. Dealership markers block mission access with an explanatory notification; wanted-level and story gates still apply.

Pickups, registered vans, tall people carriers and campers use wider browsing framing based on body dimensions, roof proportions and vehicle metadata. This includes Sadler and does not depend on a model-name list.

Dealership Sort by includes Price ascending/descending and saves its independent DealershipSortMode in settings/settings.ini. Missing prices sort last. Keyboard order is retained separately.

The Variants stage shows its Michroma instruction below the vehicle, without an upper heading or dealership price. Insufficient vehicle funds prevent continuing to Colors, show a Purchase notice without replacing footer controls and use the standard error cue. Existing customization budget failures use the same error cue.

Photo Lab entry/return invalidates reflection captures so temporary environments cannot remain cached when animation is frozen. All Countries and All Classes indicators remain independently selected until an option in their respective group is deselected.

Bunger uses a wider body framing envelope so its thin antenna and short novelty body do not produce an excessively close browsing fit.

Boxmaa shares Boxman's van framing profile without changing its native vehicle registration. Gusion uses a closer browsing fit while retaining its crane geometry.

Showroom entry starts the footer with controls. Selecting a different vehicle immediately restarts its five-second handling-data interval, followed by controls. Search/filter changes follow the same priority; rebuilding the list around the same selected vehicle does not restart it. Prologue retains its controls-only footer.

Showroom entry starts the footer with controls. Selecting a different vehicle immediately restarts its five-second handling-data interval, followed by controls. Search/filter changes follow the same priority; rebuilding the list around the same selected vehicle does not restart it. Prologue retains its controls-only footer.
