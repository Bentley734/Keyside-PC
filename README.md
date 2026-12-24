# Keyside 0.3.0 · Windows x64

The **Keyside** app on iFruit now offers up to 13 homes in single-player free roam. Jason's House in Key Lento becomes available after the fire. You can also check in at 12 hotels and motels.

This build targets GTA VI 1.0.2.1 and VISE 0.8.0 with the phone grid, story save bridge, HUD and native plugins enabled. Offline tests use a simulated VISE host. Phone focus, controller routing, payments, interior access and reception positions still need an in-game check. Back up your story saves and try a separate slot first.

## Install

1. Close the game and VODKA. Extract the package outside the runner folder.
2. Run `.\Install.ps1` in PowerShell from the extracted folder. It installs to `%LOCALAPPDATA%\VODKA\plugins\Keyside.asi` and accepts `-WhatIf` or `-VodkaDir 'D:\VODKA'`. It recognizes active or disabled builds of 0.1.0 and 0.2.0 and backs them up as `Keyside-v<version>.asi.disabled` outside the plugins folder. It leaves unrecognized builds alone.
3. Keep `enable_overlay = true` in `vise.ini`. Disable Homestead, No Vacancy and other mods that restore Jason's house, including Home Sweet Home. Keep the Homestead **data folder** for the photographs. Keyside uses its own deeds and does not import purchases from other apps.
4. Start the game, load a story save and enter free roam. The runner's `vise.log` should show `[Keyside] Ready` and `Story records ready`. Stay out of missions and clear any wanted level before buying or resting.

Keyside uses the native plugin loader. The Luau scripts folder, existing phone apps, launcher bindings and game archives need no edits. Install, update or remove the plugin only with the game closed. To uninstall, move `Keyside.asi` out of `plugins`. This does not reverse money spent or in-game time.

## Homes on iFruit

Open iFruit, select the teal **Keyside** icon with the white house and press **A** or **Enter**. If your home screen is full, try **LB/RB** or **Page Up/Page Down** on a VISE build with paging. The original Vice City Real Estate app still handles garages. Keyside draws its listings on the handset, with a HUD view when the phone model is hidden.

| Action | Controller | Keyboard |
| --- | --- | --- |
| For sale / My homes | D-pad left or right | Left or right |
| Move between listings or options | D-pad up or down | Up or down |
| Select | A | Enter |
| Go back one page | B | Backspace |
| Return directly to iFruit from any listing | View | Esc |
| Put the phone away from the iFruit grid | B | Backspace |

From the main list, press **B** once to return to iFruit. Release it and press **B** again to put the phone away. Holding **B** counts as one press.

Open a home and choose **Get directions** to inspect it first. **Buy home** opens a price and balance check with **Cancel** selected. Choose **Pay** to use the spendable BuckMe balance. No cash is taken from your wallet for a house. The account shown can differ from the game's combined bank total. **Manually save the game after buying**. Deeds and custom points are staged in a VISE story record until you save. Loading an older slot restores its older records.

Owned homes get teal map icons. Walk to the entrance or the interior rest point for **Rest at home**. Rest for four or eight hours for free. To move a rest point, stand near the home's interior, open **Keyside → My homes**, choose that home and select **Set rest spot here**. Save again to keep the change. Door locks, vehicle storage, pets, respawns and the game's own safehouse flags stay unchanged. If an interior is locked, the exterior rest point still works.

## Jason's House in Key Lento

1. Load a save after Chapter 1 in which the house has burned. In free roam, open **iFruit → Keyside → For sale → Jason's House**. The listing stays hidden while the original house is intact. **Get directions** lets you visit without changing anything.
2. Select **Buy & restore**, review the remaining balance, then choose **Pay $75,000**. Cancel is selected by default. Repairs and furnishings are included in the one-time price. The purchase requests the original building and moves the deed to **My homes**.
3. Take the route to Key Lento. Within 320 metres, Keyside waits for the upstairs interior, restores the roof, stairs and furnishings, and clears the burned shell and debris. Give the game a few seconds to stream the house. Keyside enables free rest after checking the result. The success line in `vise.log` starts with `[Keyside] Key Lento restored`.
4. **Make a manual save in a separate slot** to keep the deed. Keyside reapplies the restoration when you return on that save. Keep the plugin enabled. Older builds cannot read a deed for this home.

An initial map request failure triggers payment rollback. If the room loads slowly after the deed is issued, Keyside retries without charging again. If the house still looks burned, check **My homes**, close the phone, clear any wanted level and return on foot outside a mission. Check `vise.log` for `Key Lento` messages. Do not run a second house restoration mod.

This feature uses the game's existing map and interior variants. It skips updates during missions, cutscenes and player switches. Story scripts can still change the area. It leaves the main story, character routines, garage and native safehouse ownership alone. The rest prompt is Keyside's. Keyside never edits save files directly.

## Staying overnight

Follow a yellow house icon. Walk up to the check-in point on foot and use **Rent a room**. Select four hours for **$60** or eight for **$100**. You pay from your wallet. During the fade, the game advances the clock and Keyside requests full health, stamina and unlocked Focus. You wake where you checked in. No persistent room or teleport is involved. Leaving the point or backing out before payment cancels the stay.

Press **J** on foot with the phone down for hotel options. Left and right switch hotels. Up and down select directions, placing the desk at your feet within 65 metres of the original entrance, restoring the original entrance, or hiding and showing the yellow icons. Enter applies the choice. Save the game to retain changes. These are independently mapped check-ins. See [location notes](LOCATIONS.md) for tricky entrances.

## Listing photographs

Keyside reads installed photographs from `mods\Homestead\properties` and matches them to coordinates in `mods\Homestead\listings.tsv`. The Homestead DLL need not be running. The ZIP contains no game assets or third-party photos.

For a custom picture, put a landscape JPG or PNG at `plugins\Keyside\photos\<id>.jpg` or `<id>.png` under the runner. For example, `formosa.jpg` replaces the Formosa Cottage image. Use 16:9 or wider, with the house near the middle. The list uses a tighter crop than the detail page. Restart to refresh cached images. The IDs are in `listings.json` in the ZIP or `src/catalog.json` in the project. Personal JPGs take priority, followed by personal PNGs, local Homestead photos and finally an illustration.

## Troubleshooting

- If the icon is missing, check for `[Keyside] Keyside registered on iFruit` in `vise.log`, then close and reopen the phone to refresh its grid. VISE must have its phone apps and overlay enabled. Version 0.2.0 ignores the old real estate label setting.
- If a save is unavailable, reload it after Keyside starts. Unreadable data blocks payments. If a payment mismatch is reported, check the balance and reload a known good slot before continuing. VISE can accept a record and the game can later fail to save it. Verify a manual save and reload before relying on the new deed.
- Map style availability depends on VISE. If it cannot create a custom color, a normal safehouse symbol is used.

## Development

Run `Build.cmd` from the source project with Python 3 and Visual Studio C++ x64 Build Tools installed. It validates the catalog, builds the ASI, runs the offline plugin, phone and gameplay tests, renders previews in `build`, and checks the ZIP. The runtime uses the bundled VISE SDK headers under their MIT license. The compiled package includes no loader or game files.

Gameplay references are [No Vacancy](https://gta6-mods.fr/en/no-vacancy/) by marcel and [Homestead](https://git.gtahub.st/seven/homestead) by seven. The phone controls and handset rendering build on the local iFruit / BentleyPhone examples.

The Key Lento map identifiers, chapter check and appearance data use [Home Sweet Home v0.4.0](https://github.com/sjackp/Home-Sweet-Home/tree/v0.4.0) by its contributors under the MIT license. See `HOME-SWEET-HOME-LICENSE.txt`. Keyside applies these settings through VISE and runs independently of that mod.

## Development builds

The project root contains the regular 0.3.0 release. Each directory under [variants](variants) is an independent source tree with its own build script, test suite, catalogs and packaging instructions. Build from one directory at a time. The test editions price Jason's House at $1. Use a separate save for testing.

| Version | Change |
|---|---|
| [0.3.0-test.1](variants/0.3.0-test.1/) | Test pricing |
| [0.3.1-test.1](variants/0.3.1-test.1/) | Resident access and activities |
| [0.3.2-test.1](variants/0.3.2-test.1/) | Post-fire behavior |

Local listing photos and saved deeds stay on the player's computer. A fresh checkout generates its includes from the JSON catalogs with Python 3 before compiling.
