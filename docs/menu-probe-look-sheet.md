# Menu probe: look sheet (launch 1)

For the IC, one launch with the probe pak (`~/tools/ow2ds-pak/probe-26780545/`, game build 26780545). Open Options from the main menu or the pause menu. Look at two tabs, change nothing, and answer in one line, for example:

`A yes, B no, C no, D yes, E heading yes "Fifth Sense", E1 ok, E2 yes, E3 ok + description ok, MISSING nowhere, other labels normal`

Each probe row is an On/Off switch that defaults to Off and controls nothing: no part of the mod or the game reads it. Leave them as they are.

## Controls tab

Find the controller section: the one with **Controller Pitch Multiplier**.

| | Look for | Expected text | Answer |
|---|---|---|---|
| A | directly under **Controller Pitch Multiplier** | **Adaptive Triggers** | yes / no |
| C | under A (or under Controller Pitch Multiplier if A is missing) | **Recoil** | yes / no |
| B | the last row of the controller section | **Light Bar** | yes / no |

At the very end of the Controls tab, below the controller section:

| | Look for | Expected text | Answer |
|---|---|---|---|
| E heading | a new section heading | **Fifth Sense** | yes, as text / yes, other text (write it) / no heading |
| E1 | first row under it | **Shot Kick** | ok / other text (write it) / missing |
| E2 | second row | **Volume** | yes / no |
| E3 | third row | **Fifth Sense Probe E3**. Select it: the description panel should read **Probe E3: this description is the mod's own text.** | label ok / description ok / other text (write it) |

## Gameplay tab

| | Look for | Expected text | Answer |
|---|---|---|---|
| D | directly under **Conversation Camera Sway** | **Strength** | yes / no |

## Everywhere

- **MISSING**: does any text anywhere in the menus start with "MISSING"? Answer: nowhere, or where.
- **Other labels**: are the game's own Options labels and the main menu text unchanged? Answer: normal, or what changed.

## What each answer means

| Answer | Means | Next |
|---|---|---|
| A yes, C no | The Controls tab shows only rows tagged under `OEIUserSetting.Controls`. Confirms the cause of the missing row. | Real rows use `OEIUserSetting.Controls.FifthSense.*` tags. |
| A yes, C yes | The tag is not the filter. | Position (B) or something else hid the T36 row. |
| A yes, B no | Rows after the dropped Adaptive Triggers and Light Bar rows are lost too. | Keep our rows before them, or in our own group. |
| A yes, B yes | Position does not matter. | |
| A no | Nothing we add to the controller section draws. | Rely on D and E. |
| D yes | A tab without a tag of its own (Gameplay) takes any tag. | A fallback place for our rows. |
| E heading yes, "Fifth Sense" | Our own heading and our own strings both work. | The release layout: the five real rows under "Fifth Sense". |
| E heading yes, other text (for example "MISSING..." or blank), E2 yes | The group draws, but our strings did not load. | Strings: fall back to the Lua route (docs/settings-integration.md). |
| E heading no, E2 no | A group of our own is not drawn. | Put the rows into the controller section instead (depends on A and B). |
| E1, E3 label ok | Our labels work. | |
| E3 description ok | Our descriptions work too. | |
| MISSING anywhere else, or game labels changed | Our string bundle replaced a game table instead of adding to it. | Remove the pak at once (`install.ps1 -NoMenuPak` or uninstall). The string route is then wrong. |

If the E heading shows text other than "Fifth Sense": a missing string most likely shows as "MISSING:" plus some identifier (the game has that format), possibly as blank. That is why E2 carries a label from the game's own strings: it shows that the group is there even when our text is not.

## Undo

Close the game, then run `install.ps1 -NoMenuPak` (or uninstall). That removes the four pak files. The save may keep the probe rows' Off values under their probe tags; nothing reads them.
