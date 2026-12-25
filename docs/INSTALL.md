# Installing

You need Beat Saber **1.45.3_30054** on the headset, already modded with Scotland2 (ModsBeforeFriday does this).

1. Connect the headset and open your mod manager. For ModsBeforeFriday that is https://mbf.bsquest.xyz in a Chromium browser.
2. Install its core mods if it offers them.
3. Upload `CustomScoring.qmod`. The manager downloads any missing dependency: beatsaber-hook, custom-types, BSML, MetaCore, MetaCoreBS, Paper and Flamingo.
4. Start the game. **Custom Scoring** should be in the mod buttons of the main menu.
5. Open it, choose or duplicate a profile, switch on **Use custom scoring**, and play in Solo or Party.

Custom scoring is off after installing. To go back to normal scores and leaderboards, switch it off.

## If something is wrong

- **"CUSTOM SCORING IS OFF" in red during a map**: the line under it gives the reason.
- **No menu button**: the mod did not load; check that the game version matches exactly.
- **Anything else**: switch on *Advanced → Debug log*, play a map, and look at `CustomScoring.log` under `/sdcard/ModData/com.beatgames.beatsaber/logs2/`.
- **The game crashes**: remove the mod in the mod manager. Profiles stay in `/sdcard/ModData/com.beatgames.beatsaber/Mods/CustomScoring/`.
