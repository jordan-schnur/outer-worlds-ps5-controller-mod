# Coverage survey (T30)

What in The Outer Worlds 2 the controller features should respond to, what the mod handles today, and what it misses. Written 2026-12-12 from the game's own class headers, the live object dump of a gameplay session, the pak file listing and assets extracted from the installed game. Names, counts and a few numbers only; no game data is reproduced here.

## How to read this

**Sources** (all local, none committed): `H:` is the UE4SS class header dump (`Arkansas.hpp` unless another file is named; the number is a line); `D:` is the object dump of gameplay run 5 (an object or property seen in a running game); `A:` is a value read from an asset extracted with `tools/extract-data` (1,400 assets in two batches: every `Weapon_*`, the weapon visuals, mode, gadget, grenade, damage type and settings menu assets, and the twelve force-feedback assets); `L:` is a Lua module of this mod.

**What the mod does today** was read in `lua/OW2DualSense/Scripts/ow2ds/` (`modes.lua`, `names.lua`, `game.lua`, `state.lua`, `lightbar.lua`, `datatables.lua`, `poller.lua`, `main.lua`). The mod polls every 250 ms and reads only the names in `names.lua`. It registers no hooks and binds no delegates (see `docs/lua-mod.md`), so a signal that exists only as a delegate counts as **cannot be covered with reflected state**.

**Status words**
- *covered*: the mod reads a signal and acts on it. "Confirmed in play" is added only where the IC confirmed it in play (input, gated haptics, icons, the time-dilation light bar, per-weapon triggers for the tactical rifle, the burst SMG and the telescoping staff). Everything else marked covered has never been seen in a game.
- *partly covered*: some of the item is handled, or it is handled by accident of another mapping.
- *not covered*: a pollable signal exists (a getter, a property or an array) and the mod does not read it.
- *cannot be covered with reflected state*: the only signal found is a delegate or an event function.

**Counts**

| What | Count |
|---|---|
| `Weapon_*` blueprint classes found | 302 (plus 2 `WeaponBP_Unarmed_*`) |
| of which player-side / NPC-only / abstract base | 275 / 26 / 1 |
| Player-side families (directory under `Blueprints/WEAP`) | 36 (33 ranged, 3 melee, see 1.2) |
| Player-side tiers | 56 base, 142 modded, 40 unique, 37 other variants |
| Stats per weapon in `weapon_stats.json` | 83 (see 1.7) |
| Fire-mode blueprint classes | 9 (`FireMode_Base`, `_Handgun`, `_LongGun`, `_HeavyWeapon`, `_NPC`; `MeleeMode_Base`, `_Light`, `_Heavy`, `_NPC`) |
| Native weapon-mode classes | 6 (`UWeaponMode`, `URangedMode`, `UFireMode`, `UBeamMode`, `UMeleeMode`, `UMeleeMultiDamageTypeMode`); two are used by no weapon blueprint |
| `EFireMode` values / trigger profile keys in the game's data | 6 real values plus `None` / 6 common keys plus 1 custom |
| Gadget classes | 6 (`Gadget_Xray`, `_Shield`, `_TTD`, `_Dematerializer`, `_DoubleJump`, `_RiftDevice`) |
| Throwable classes (player) | 10 grenade blueprints plus 2 more recipes (distraction device, concussive mine) |
| Damage types (`EIndianaDamageType`) | 6 real (`Physical`, `Plasma`, `Shock`, `Corrosion`, `NRay`, `Frost`) plus `Invalid`; the light bar data has 7 colours |
| Status effects | 116 native `UStatusEffect` subclasses, 87 blueprint `SE_*` classes in the SDK dump, 54 with HUD visuals assets (`StatusEffectUIVisuals_*`) |
| Force-feedback assets | 12 (the ticket said 11), all rumble-motor channels only |

**Weapon that owns the custom trigger entry** (string table 2, id 4754): `Weapon_SPCL_Minigun_Unique_Base` (the player's minigun), and three NPC minigun classes that share its name id (`_T4_NPC`, `_T5_NPC`, `_BOSS_NPC`). A: weapon `Name.StringID` and `AdaptiveTriggerProfiles` custom key. The mod tries this key first (`datatables.lua` `select`).

## 1. Weapons

### 1.1 Mode classes and what our mapping does with them

301 of the 302 weapon blueprints (all but the abstract `Weapon_Base`) have a `PrimaryMode` subobject of exactly one of five blueprint classes. No extracted weapon uses `UBeamMode` or `UMeleeMultiDamageTypeMode`, so the beam weapons (spin beam, slow beam) are plain `FireMode_*` objects.

| Mode class | Parent chain | Weapons using it (primary) | `modes.lua` picks |
|---|---|---|---|
| `FireMode_LongGun_C` | `FireMode_Base_C` > `UFireMode` > `URangedMode` > `UWeaponMode` (A: CDO template; H: 22421) | 109 | the `EFireMode` value, by name |
| `FireMode_Handgun_C` | same | 65 | same |
| `FireMode_HeavyWeapon_C` | same | 48 | same |
| `FireMode_NPC_C` | same | 0 extracted weapons use it as primary | same (NPC only) |
| `MeleeMode_Light_C` | `MeleeMode_Base_C` > `UMeleeMode` > `UWeaponMode` (H: 28969) | 42 (plus both unarmed) | `Melee` |
| `MeleeMode_Heavy_C` | same | 37 | `Melee` |
| `MeleeMode_NPC_C` | same | 0 | `Melee` |
| `UBeamMode` (native, H: 16765) | `URangedMode` | none found | no class in its chain contains `FireMode` or `MeleeMode`, so the mapping returns no mode and no triggers; harmless today because no weapon uses it |
| `UMeleeMultiDamageTypeMode` (H: 29003) | `UMeleeMode` | none found | `Melee`, because the chain includes the parent `UMeleeMode` |

The mapping rule is in `L: game.lua group_weapon` and `modes.lua trigger_mode_for`: a class chain containing `MeleeMode` gives `Melee`; one containing `FireMode` gives the `UFireMode.FireMode` value by name (`Automatic`, `Burst`, `Charge`, `SemiAutomatic`, `BurstCharge`); `None` or unreadable gives nothing. Fire modes found in the weapon data: `SemiAutomatic` 85 classes, `Burst` 32, `Charge` 27, `BurstCharge` 7, explicit `Automatic` 1, and 57 with no value written anywhere in their blueprint chain.

**Not determined: the 57 weapons that write no `FireMode`.** The extractor omits properties equal to the class default, and the default of `UFireMode.FireMode` is set in native code that the headers do not show. Every one of the 57 belongs to a family that must be automatic (wild-spray and tri-bolt SMGs, full-auto shotguns, standard and mobility assault rifles, fast-heat and slow-beam LMGs, the spin beam, the minigun). The default is therefore almost certainly `Automatic` (value 1). The mod reads the live value, so it does not depend on this, but a play session should confirm the log line `fire mode ... trigger mode Automatic` for one of them.

Trigger profile keys in the game's data (A: `AdaptiveTriggerProfiles`): `Melee` (a `Feedback` profile), `Automatic`, `Burst`, `Charge`, `SemiAutomatic`, `BurstCharge` (all `Weapon` profiles), one custom entry (the minigun's, a `Weapon` profile). Every `AlternativeFireProfile` (the left trigger) is `None`, so the mod's left trigger is always off. No key is missing for any fire mode that a weapon uses.

### 1.2 Family table legend

The table is in 1.5, after the flags. In it, the class counts are base/modded/unique. `Mode` and `Key` are what the live read should return and which profile key the mapping picks (`Automatic*` is the unwritten default above). `Shot` is `ShotTime` in seconds (`UFireMode.ShotTime`, H: 22421 block, A: mode object), `Burst` is `ShotsPerBurst`, `Charge` is `AmmoMaxCharge`, `Pool` is `StandardAmmoPool.PoolSize` (whether this is the magazine is **not confirmed**: values such as 100 for a basic assault rifle look like a pool, and the minigun's 99999 is a placeholder), `Rech` is `bRequiresReChamberOnFire`, `Secondary` is a `SecondaryMode` subobject, `FF fire` is the force-feedback effect on the weapon's fire (or melee swing) event (A: weapon visuals, `UForceFeedbackEventEffect`).


### 1.3 Flags: modes our mapping does not recognise or maps doubtfully

None of the 302 classes falls outside `FireMode_*` / `MeleeMode_*`, so nothing is *unrecognised*. These are mapped, but the mapping says less than the weapon does. Each is a candidate for a play test.

| Weapon (class or family) | Why doubtful | Today |
|---|---|---|
| `Weapon_SPCL_Minigun_Unique_Base` (custom entry) | Spin-up and spin-down are weapon states (`EWeaponState::SpinningUp`, `SpinningDown`, H: Arkansas_enums.hpp 7321 block), and the fire effect fires on `SpinningUp`. It has a `SecondaryMode`. The game's custom profile is a single `Weapon` profile. | Custom profile sent; spin states unread; secondary ignored |
| `Class_SPCL/Spinbeam` (5, incl. the zyranium ray), `Class_LMG/LMG_Slowbeam` (6, incl. the chainspark cannon) | Beam weapons that are plain `FireMode_HeavyWeapon` objects with the unwritten default (`Automatic`). `EWeaponState::BeamLocked` and `UBeamMode.GetBeamLockProgress` (H: 16785) exist but no weapon uses `UBeamMode`. | `Automatic` profile, a per-round vibration; wrong feel for a continuous beam if the game's data was written for rounds |
| `Class_SPCL/BigBang` (1) | `Charge`, `ShotTime` 3.0 s, pool 2 | `Charge` |
| `Class_SPCL/ShrinkRay` (1) | `Charge` with `AmmoMaxCharge` 111 and pool 333 | `Charge` |
| `Class_SPCL/Armageddon` (1) | Primary `Burst` (heavy-weapon object), secondary a `Charge` long-gun object | `Burst` on the right trigger; the charge secondary ignored |
| `Class_LMG/LMG_FastHeat` (6), `LMG_LightBurst` (9) | Each has a `SecondaryMode` (a heavy-weapon object, `FireMode` unwritten) | Secondary ignored |
| `Weapon_TelescopingStaff_Unique_Thunderstruck` | The only melee weapon with a secondary mode, a `SemiAutomatic` heavy-weapon object (a ranged alt attack on a staff) | `Melee` for the primary; secondary ignored. The observed staff in play is the base class, not this unique |
| `Class_LNCH/LockOn` (6), `Class_LNCH/Multi` (2) | Launchers; the lock-on launcher locks onto targets. `Multi` has no `FireMode` written (default) and pool 4 | `SemiAutomatic` and `Automatic*` |
| `Weapon_PI_Dematerializer_Base` (`Class_PI/Rift`) | `bIsGadgetWeapon = true`: the weapon is equipped by `UGadgetDematerializer` (H: 22794) while the gadget is used, so `EquippedWeapon` changes for the length of the use. `Charge`. | `Charge`, applied whenever the gadget weapon is the equipped weapon |
| `Class_SPCL/DanceSaber` (1) | Category `Melee.Light` but `MeleeMode_Heavy`, one of the "special" science weapons | `Melee` |
| `Weapon_Base`, `WeaponBP_Unarmed_Melee`, `WeaponBP_Unarmed_AuntieMechArm` | Fists and the abstract base; unarmed uses `MeleeMode_Light` | `Melee` for unarmed. Whether `EquippedWeapon` is set while unarmed is not known |
| 41 rechambering classes (`PI/Versatile` 11, `MR/Tactical` 9, `SR/Accurate` 8, `SG/Pump` 7, `SR/Damage` 6) | `bRequiresReChamberOnFire`: after each shot the weapon cycles (`UWeapon.IsRechambering`, H: 39748). The tactical rifle, observed in play, is one of them. | A semi-auto profile that does not know the weapon is mid-cycle |

### 1.4 Force feedback per family

The weapon visuals (`P1P_Visuals_*`, `Shared_Visuals_*`) map weapon events and states to `UForceFeedbackEventEffect` objects (H: 22734, which also has `bLooping` and `bCancelable`). The game sends these as rumble through the controller path our DLL already renders. The effect on the fire (or melee swing) event, by family:

- `RangedShootLight` (pistol-class fast and light weapons): `PI/Burst`, `PI/Goo`, `PI/Plasma`, `PI/Standard`, `SMG/HeavyBurst`, `SMG/TriBolt`, `SMG/WildSpray`, `SPCL/Spinbeam`.
- `RangedShootMedium`: `AR/*` (all three), `LMG/*` (all three), `MR/*` (all three), `PI/LongShot`, `PI/Rift`, `PI/Versatile`, `SG/Fullauto`, `SPCL/Minigun`, `SPCL/ShrinkRay`.
- `RangedShootHeavy`: `LNCH/LockOn`, `LNCH/Multi`, `PI/Rocket`, `SG/Pump`, `SG/Semiauto`, `SPCL/Armageddon`, `SPCL/BigBang`, `SPCL/PopupGun`, `SR/Accurate`, `SR/Damage`.
- Melee light (`MeleeLt`, `DanceSaber`): `MeleeSwing` on the attack events, `MeleeHitBlocked` on `Recoil`. Melee heavy (`MeleeHvy`): `MeleeSwingHeavy` on attack and power events (34 of 36), `MeleeHitBlocked` on `Recoil`. `QuickMelee` plays `MeleeHitLight` (40 visuals) or `MeleeHitHeavy` (8).
- Charge: every ranged visuals class, including weapons that never charge, has `RangedChargeLoop` on `EWeaponState::Charging` (looping, 78 effect objects, all `bLooping`) and `RangedChargeFull` on `EWeaponEvent::ChargeMax`. The minigun uses `RangedChargeLoop` on `SpinningUp` and `SpinningDown`.
- Gaps in the data: 26 effect objects in the visuals have no effect assigned; five of six `LMG_FastHeat` classes, one `LNCH/LockOn`, one `LNCH/Multi` and one `SMG/HeavyBurst` class show no fire effect in the visuals this survey resolved; treat that as unconfirmed, since their visuals may sit in a file the survey did not follow.

### 1.5 Family table

| Family | Classes (base/mod/unique) | Mode class | Key | Shot | Burst | Charge | Pool | Rech | Secondary | FF fire |
|---|---|---|---|---|---|---|---|---|---|---|
| `Class_AR/LongBurst` | 9 (2/6/1) | FireMode_LongGun | Burst | 0.075 | 2 | - | 30 | - | - | RangedShootMedium, - |
| `Class_AR/Mobility` | 6 (2/3/1) | FireMode_LongGun | Automatic* | 0.085 | - | - | 30 | - | - | RangedShootMedium |
| `Class_AR/Standard` | 8 (2/5/1) | FireMode_LongGun | Automatic* | 0.1 | 1 | - | 100 | - | - | RangedShootMedium |
| `Class_LMG/LMG_FastHeat` | 6 (2/3/1) | FireMode_HeavyWeapon | Automatic* | 0.125-0.1625 | 2 | - | 90-100 | - | FireMode_HeavyWeapon | -, RangedShootMedium |
| `Class_LMG/LMG_LightBurst` | 9 (2/6/1) | FireMode_HeavyWeapon | Burst | 0.166 | - | - | 21 | - | FireMode_HeavyWeapon | RangedShootMedium |
| `Class_LMG/LMG_Slowbeam` | 6 (2/3/1) | FireMode_HeavyWeapon | Automatic* | 0.075 | 1 | - | 100 | - | - | RangedShootMedium |
| `Class_LNCH/LockOn` | 6 (2/2/2) | FireMode_HeavyWeapon | SemiAutomatic | 0.683 | 2 | - | 2-96 | - | - | -, RangedShootHeavy |
| `Class_LNCH/Multi` | 2 (2/0/0) | FireMode_Handgun | Automatic* | 0.233 | - | - | 4 | - | - | -, RangedShootHeavy |
| `Class_MELEE/MeleeHvy` | 28 (0/6/8) | MeleeMode_Heavy | Melee | - | - | - | 4 | - | FireMode_HeavyWeapon | MeleeSwingHeavy, - |
| `Class_MELEE/MeleeLt` | 37 (0/18/3) | MeleeMode_Light | Melee | - | - | - | - | - | - | MeleeSwing |
| `Class_MR/Frontline` | 6 (2/3/1) | FireMode_LongGun | SemiAutomatic | 0.23 | - | - | 20 | - | - | RangedShootMedium |
| `Class_MR/Standard` | 12 (2/9/1) | FireMode_LongGun | Charge | 0.23 | 2 | 6 | 100 | - | - | RangedShootMedium |
| `Class_MR/Tactical` | 9 (2/5/2) | FireMode_LongGun | SemiAutomatic | 0.13 | 1 | 3 | - | yes | - | RangedShootMedium |
| `Class_PI/Burst` | 8 (3/5/0) | FireMode_Handgun | Burst | 0.083 | - | - | 24-33 | - | - | RangedShootLight |
| `Class_PI/Goo` | 11 (2/8/1) | FireMode_Handgun | Charge | 0.166 | 4 | 4 | 32 | - | - | RangedShootLight |
| `Class_PI/LongShot` | 10 (2/8/0) | FireMode_Handgun | SemiAutomatic | 0.4 | 2 | - | 6 | - | - | RangedShootMedium |
| `Class_PI/Plasma` | 7 (2/5/0) | FireMode_Handgun | BurstCharge | 0.13 | 1 | - | 66 | - | - | RangedShootLight |
| `Class_PI/Rift` | 1 (0/0/0) | FireMode_Handgun | Charge | 0.166 | - | - | - | - | - | RangedShootMedium |
| `Class_PI/Rocket` | 6 (2/3/1) | FireMode_Handgun | SemiAutomatic | 0.333 | - | - | 1 | - | - | RangedShootHeavy |
| `Class_PI/Standard` | 8 (2/4/2) | FireMode_Handgun | SemiAutomatic | 0.17-0.21 | - | - | 16 | - | - | RangedShootLight |
| `Class_PI/Versatile` | 11 (2/7/2) | FireMode_Handgun | SemiAutomatic | 0.1 | 2 | - | 8 | yes | - | RangedShootMedium |
| `Class_SG/Fullauto` | 8 (2/5/1) | FireMode_LongGun | Automatic* | 0.15 | 1 | - | 48 | - | - | RangedShootMedium |
| `Class_SG/Pump` | 7 (2/4/1) | FireMode_LongGun | SemiAutomatic | 0.3 | 2 | - | 6 | yes | - | RangedShootHeavy |
| `Class_SG/Semiauto` | 8 (2/4/2) | FireMode_LongGun | SemiAutomatic | 0.25-0.4 | 1 | 3 | 3 | - | - | RangedShootHeavy |
| `Class_SMG/HeavyBurst` | 6 (2/2/2) | FireMode_LongGun | Burst x5, Automatic x1 | 0.07-0.4 | 4 | - | 12-40 | - | - | RangedShootLight, - |
| `Class_SMG/TriBolt` | 7 (2/4/1) | FireMode_LongGun | Automatic* | 0.1 | 1 | - | 50-99 | - | - | RangedShootLight |
| `Class_SMG/WildSpray` | 8 (2/5/1) | FireMode_LongGun | Automatic* | 0.07 | 2 | - | 53 | - | - | RangedShootLight |
| `Class_SPCL/Armageddon` | 1 (0/0/0) | FireMode_HeavyWeapon | Burst | 0.683 | 2 | - | 72 | - | FireMode_LongGun | RangedShootHeavy |
| `Class_SPCL/BigBang` | 1 (0/0/0) | FireMode_HeavyWeapon | Charge | 3 | 2 | - | 2 | - | - | RangedShootHeavy |
| `Class_SPCL/DanceSaber` | 1 (0/0/0) | MeleeMode_Heavy | Melee | - | - | - | - | - | - | MeleeSwing |
| `Class_SPCL/Minigun` | 1 (1/0/0) | FireMode_HeavyWeapon | Automatic* | 0.133 | - | - | - | - | FireMode_HeavyWeapon | RangedShootMedium |
| `Class_SPCL/PopupGun` | 1 (0/0/0) | FireMode_LongGun | SemiAutomatic | 0.4 | 1 | 3 | 3 | - | - | RangedShootHeavy |
| `Class_SPCL/ShrinkRay` | 1 (0/0/0) | FireMode_Handgun | Charge | 0.166 | 4 | 111 | 333 | - | - | RangedShootMedium |
| `Class_SPCL/Spinbeam` | 5 (2/2/1) | FireMode_HeavyWeapon | Automatic* | 0.16 | - | - | 100 | - | - | RangedShootLight |
| `Class_SR/Accurate` | 8 (2/4/1) | FireMode_LongGun | SemiAutomatic | 0.166 | - | - | 5 | yes | - | RangedShootHeavy |
| `Class_SR/Damage` | 6 (2/3/1) | FireMode_LongGun | SemiAutomatic x5, Charge x1 | 0.25 | 2 | 33-66 | 66 | yes | - | RangedShootHeavy |

`Classes` counts all player-side classes in the family, so a family's total can exceed base+modded+unique where it has other variants. Status for every row above: *covered, not seen in play*, except `Class_MR/Tactical` (tactical rifle, semi-automatic), `Class_SMG/HeavyBurst` (burst SMG) and `Class_MELEE/MeleeHvy` telescoping staff, which are *covered, confirmed in play* for the base class played. Rows with a secondary mode, a rechamber cycle or a note in 1.3 are *partly covered* for the weapon as a whole: the primary trigger is right, the rest is not read.

### 1.6 Appendix A: every weapon class, by family

Class names are the blueprint names without the `Weapon_` prefix and `_C` suffix.

- `Class_AR/LongBurst` (9): AR_LongBurst_BASE, AR_LongBurst_Base_WithMesh, AR_LongBurst_Modded_BurnBarrel, AR_LongBurst_Modded_ExplosiveRounds, AR_LongBurst_Modded_Prism, AR_LongBurst_Modded_Prism_TracingRounds, AR_LongBurst_Modded_Telescopic, AR_LongBurst_Modded_TracingUnit, AR_LongBurst_Unique_TheOracle
- `Class_AR/Mobility` (6): AR_Mobility_BASE, AR_Mobility_Base_WithMesh, AR_Mobility_Modded_DoubleBarrel_AdvancedMag_ReflexOptics, AR_Mobility_Modded_Reflex, AR_Mobility_Modded_ZapBarrel_AcceleratedBursts_ReflexOptics, AR_Mobility_Unique_TheBulletBlender
- `Class_AR/Standard` (8): AR_Standard_BASE, AR_Standard_Base_WithMesh, AR_Standard_Modded_AdvancedEnergyModulator, AR_Standard_Modded_Micro-Reflex, AR_Standard_Modded_Micro-Reflex_ChargedBurst_CutDownBarrel, AR_Standard_Modded_Prism, AR_Standard_Modded_Prism_AdvancedEnergyModulator_ReinforcedBarrel, AR_Standard_Unique_Aggravator
- `Class_LMG/LMG_FastHeat` (6): LMG_FastHeat_BASE, LMG_FastHeat_Base_WithMesh, LMG_FastHeat_Modded_CutDownBarrel, LMG_FastHeat_Modded_DoubleBarrel, LMG_FastHeat_Modded_TracingUnit, LMG_FastHeat_Unique_Agatha
- `Class_LMG/LMG_LightBurst` (9): LMG_LightBurst_BASE, LMG_LightBurst_Base_WithMesh, LMG_LightBurst_Modded_AcceleratedBursts, LMG_LightBurst_Modded_AdvancedMag, LMG_LightBurst_Modded_BurnBarrel, LMG_LightBurst_Modded_PlasmaBarrel_AdvancedMag, LMG_LightBurst_Modded_SawedOffBarrel, LMG_LightBurst_Modded_SawedOffBarrel_AcceleratedBursts, LMG_LightBurst_Unique_CoverFire
- `Class_LMG/LMG_Slowbeam` (6): LMG_Slowbeam_BASE, LMG_Slowbeam_Base_WithMesh, LMG_Slowbeam_Modded_BiomassConverter, LMG_Slowbeam_Modded_Micro-Reflex, LMG_Slowbeam_Modded_Telescopic, LMG_Slowbeam_Unique_ChainsparkCannon
- `Class_LNCH/LockOn` (6): LNCH_Lockon_BASE, LNCH_Lockon_Base_WithMesh, LNCH_Lockon_Modded_BurnBarrel, LNCH_Lockon_Modded_DoubleBarrel, LNCH_Lockon_Unique_BoarstBlaster, LNCH_Lockon_Unique_PitchballMachine
- `Class_LNCH/Multi` (2): LNCH_Multi_BASE, LNCH_Multi_Base_WithMesh
- `Class_MELEE/MeleeHvy` (28): FrostScythe_BASE, FrostScythe_Base_WithMesh, FrostScythe_Unique_PrototypeNRadiatedScythe, PitchballStick_Base_WithMesh, PlasmaJack_BASE, PlasmaJack_Unique_Jackpot, PulseHammer_BASE, PulseHammer_Base_WithMesh, PulseHammer_Modded_CombatGrip, PulseHammer_Modded_CombatGrip_PlasmaHead, PulseHammer_Modded_ExpertGrip_HeavyHead, PulseHammer_Unique_WhamBam, TelescopingStaff_AuntieHead, TelescopingStaff_Base, TelescopingStaff_MoonManHead_Base_WithMesh, TelescopingStaff_Unique_MatronsMauler, TelescopingStaff_Unique_Premium_Moonman, TelescopingStaff_Unique_Thunderstruck, TossballStick_BASE, TossballStick_Base_WithMesh, TossballStick_Modded_CombatGrip, TremorCleaver_BASE, TremorCleaver_Base_WithMesh, TripBlade_BASE, TripBlade_Base_WithMesh, TripBlade_Modded_SerratedBlade, TripBlade_Modded_UtilityGrip, TripBlade_Unique_CausticWaste
- `Class_MELEE/MeleeLt` (37): ImpactHammer_BASE, ImpactHammer_Base_WithMesh, ImpactHammer_Modded_CombatGrip_HeavyHead, ImpactHammer_Modded_ExpertGrip_BiomassHead, PitchballBlocker_Base_WithMesh, PlasmaCutter_BASE, PlasmaCutter_Base_WithMesh, PlasmaCutter_Modded_FocusGrip, PlasmaCutter_Modded_SerratedBlade, PlasmaCutter_Modded_ShockBlade, PlasmaCutter_Modded_UtilityGrip, PlasmaCutter_Modded_UtilityGrip_ShockBlade, PlasmaCutter_Unique_BredKnife, SentryBlade_BASE, SentryBlade_Base_WithMesh, SentryBlade_Modded_CovertGrip_FrostBlade, SentryBlade_Modded_ExpertGrip, SentryBlade_Modded_ExpertGrip_SerratedBlade, SentryBlade_Modded_SerratedBlade, SentryBlade_Unique_AdrenalineEdgeMk3, SentryBlade_Unique_MurdersBestFriend, SentryBlade_Unique_ZanesBlade, StunBaton_BASE, StunBaton_Base_WithMesh, StunBaton_Modded_DefenseGrip_FrostHead, StunBaton_Modded_FocusGrip, StunBaton_Modded_FocusGrip_PlasmaHead, StunBaton_Modded_PlasmaHead, StunBaton_Unique_BarBrawlersClub, StunBaton_Unique_Zzzapper, TossballBlocker_BASE, TossballBlocker_Base_WithMesh, TossballBlocker_Modded_CombatGrip, TossballBlocker_Modded_PlasmaHead, TossballBlocker_Modded_ShockHead, VortexMaul_BASE, VortexMaul_Base_WithMesh
- `Class_MR/Frontline` (6): MR_Frontline_BASE, MR_Frontline_Base_WithMesh, MR_Frontline_Modded_AdvancedMag, MR_Frontline_Modded_Micro-Reflex, MR_Frontline_Modded_Telescopic, MR_Frontline_Unique_CritterCatcher
- `Class_MR/Standard` (12): MR_Standard_BASE, MR_Standard_Base_WithMesh, MR_Standard_Modded_BiomassConverter, MR_Standard_Modded_EnergyModule, MR_Standard_Modded_FrostConverter, MR_Standard_Modded_ReflexOptic, MR_Standard_Modded_ReflexOptic_ReinforcedBarrel_FrostConverter, MR_Standard_Modded_ReinforcedBarrel, MR_Standard_Modded_SawedOffBarrel, MR_Standard_Modded_Telescopic, MR_Standard_Modded_Telescopic_SawedOffBarrel_EnergyModule, MR_Standard_Unique_FeedbackCannon
- `Class_MR/Tactical` (9): MR_Tactical_BASE, MR_Tactical_Base_WithMesh, MR_Tactical_Modded_ExplosiveRounds, MR_Tactical_Modded_Holo, MR_Tactical_Modded_Holo_Silencer, MR_Tactical_Modded_Prism, MR_Tactical_Modded_Silencer, MR_Tactical_Unique_DeathSentence, MR_Tactical_Unique_EmergencyStop
- `Class_PI/Burst` (8): PI_Burst_BASE, PI_Burst_Base_WithMesh, PI_Burst_Modded_AdvancedMag, PI_Burst_Modded_DoubleBarrel, PI_Burst_Modded_ExplosiveRounds, PI_Burst_Modded_ForceCharger, PI_Burst_Modded_Silencer, PI_Burst_Unique_Zyraniator
- `Class_PI/Goo` (11): PI_Goo_BASE, PI_Goo_Base_WithMesh, PI_Goo_Modded_AcceleratedBursts, PI_Goo_Modded_AcceleratedBursts_ReinforcedBarrel, PI_Goo_Modded_EnergyModule, PI_Goo_Modded_EnergyModule_ReinforcedBarrel, PI_Goo_Modded_FrostConverter, PI_Goo_Modded_FrostConverter_Silencer, PI_Goo_Modded_ReinforcedBarrel, PI_Goo_Modded_Silencer, PI_Goo_Unique_KaursKorroder
- `Class_PI/LongShot` (10): PI_LongShot_BASE, PI_LongShot_Base_WithMesh, PI_LongShot_Modded_Holo, PI_LongShot_Modded_Holo_ZapBarrel, PI_LongShot_Modded_Prism, PI_LongShot_Modded_Prism_Silencer, PI_LongShot_Modded_ReinforcedBarrel, PI_LongShot_Modded_ReinforcedBarrel_Prism, PI_LongShot_Modded_Silencer, PI_LongShot_Modded_ZapBarrel
- `Class_PI/Plasma` (7): PI_Plasma_BASE, PI_Plasma_Base_WithMesh, PI_Plasma_Modded_BiomassConverter, PI_Plasma_Modded_EnergyModule, PI_Plasma_Modded_FrostConverter, PI_Plasma_Modded_Silencer, PI_Plasma_Modded_Silencer_FrostConverter
- `Class_PI/Rift` (1): PI_Dematerializer_Base
- `Class_PI/Rocket` (6): PI_Rocket_BASE, PI_Rocket_Base_WithMesh, PI_Rocket_Modded_AdvancedMag, PI_Rocket_Modded_BurnBarrel, PI_Rocket_Modded_ZapBarrel, PI_Rocket_Unique_LittleRoar
- `Class_PI/Standard` (8): PI_Standard_BASE, PI_Standard_Base_WithMesh, PI_Standard_Modded_AcceleratedBurst, PI_Standard_Modded_AdvancedMag, PI_Standard_Modded_Holo, PI_Standard_Modded_Silencer, PI_Standard_Unique, PI_Standard_Unique_ZanesPistol
- `Class_PI/Versatile` (11): PI_Versatile_BASE, PI_Versatile_Base_WithMesh, PI_Versatile_Modded_BurnBarrel, PI_Versatile_Modded_ExplosiveRounds, PI_Versatile_Modded_ExplosiveRounds_BurnBarrel, PI_Versatile_Modded_Silencer, PI_Versatile_Modded_TracingUnit, PI_Versatile_Modded_ZapBarrel, PI_Versatile_Modded_ZapBarrel_TracingUnit, PI_Versatile_Unique_BiggestFan, PI_Versatile_Unique_Rattler
- `Class_SG/Fullauto` (8): SG_Fullauto_BASE, SG_Fullauto_Base_WithMesh, SG_Fullauto_Modded_ChargedBurst, SG_Fullauto_Modded_DoubleBarrel_ChargedBurst, SG_Fullauto_Modded_EnergyModule, SG_Fullauto_Modded_ReinforcedBarrel, SG_Fullauto_Modded_ReinforcedBarrel_EnergyModule, SG_Fullauto_Unique_TheGoomerang
- `Class_SG/Pump` (7): SG_Pump_BASE, SG_Pump_Base_WithMesh, SG_Pump_Modded_Holo, SG_Pump_Modded_Holo_ZapBarrel, SG_Pump_Modded_ReflexOptics, SG_Pump_Modded_ZapBarrel, SG_Pump_Unique_LastWhisper
- `Class_SG/Semiauto` (8): SG_Semiauto_BASE, SG_Semiauto_Base_WithMesh, SG_Semiauto_Modded_BurnBarrel, SG_Semiauto_Modded_ChargedBurst, SG_Semiauto_Modded_SawedOffBarrelNew, SG_Semiauto_Modded_TracingUnit, SG_Semiauto_Unique_IceBreaker, SG_Semiauto_Unique_TheHunt
- `Class_SMG/HeavyBurst` (6): SMG_HeavyBurst_BASE, SMG_HeavyBurst_Base_WithMesh, SMG_HeavyBurst_Modded_ExplosiveRounds, SMG_HeavyBurst_Modded_ForceCharger, SMG_HeavyBurst_Unique_Premium_Moonman, SMG_HeavyBurst_Unique_TrainingGun
- `Class_SMG/TriBolt` (7): SMG_TriBolt_Base, SMG_TriBolt_BaseWithMesh, SMG_TriBolt_Modded_BiomassConverter_RefinforcedBarrel, SMG_TriBolt_Modded_ChargedBurst, SMG_TriBolt_Modded_FrostConverter, SMG_TriBolt_Modded_FrostConverter_ReinforcedBarrel, SMG_TriBolt_Unique_NRage
- `Class_SMG/WildSpray` (8): SMG_WildSpray_BASE, SMG_WildSpray_Base_WithMesh, SMG_WildSpray_Modded_AdvancedMag, SMG_WildSpray_Modded_AdvancedMag_DoubleBarrel, SMG_WildSpray_Modded_ExplosiveRounds, SMG_WildSpray_Modded_ExplosiveRounds_ReinforcedBarrel, SMG_WildSpray_Modded_ReinforcedBarrel, SMG_Wildspray_Unique_AutoHacker5000
- `Class_SPCL/Armageddon` (1): SPCL_Science_Armageddon
- `Class_SPCL/BigBang` (1): SPCL_Science_BigBang
- `Class_SPCL/DanceSaber` (1): SPCL_Science_SpectrumDanceSaber
- `Class_SPCL/Minigun` (1): SPCL_Minigun_Unique_Base
- `Class_SPCL/PopupGun` (1): SPCL_Science_PopupGun
- `Class_SPCL/ShrinkRay` (1): SPCL_Science_ShrinkRay
- `Class_SPCL/Spinbeam` (5): SPCL_Spinbeam_Base, SPCL_Spinbeam_BaseWithMesh, SPCL_Spinbeam_Modded_EnergyModule, SPCL_Spinbeam_Modded_ZapBarrel, SPCL_Spinbeam_Unique_ZyraniumRay
- `Class_SR/Accurate` (8): SR_Accurate_BASE, SR_Accurate_Base_WithMesh, SR_Accurate_Modded_Holo_ZapBarrel, SR_Accurate_Modded_SawedOffBarrel, SR_Accurate_Modded_Silencer, SR_Accurate_Modded_ZapBarrel, SR_Accurate_Unique_RemoteDetonator, SR_Accurate_Unique_TheSimplifier
- `Class_SR/Damage` (6): SR_Damage_Base, SR_Damage_BaseWithMesh, SR_Damage_Modded_FrostConverter, SR_Damage_Modded_Prism_BiomassConverter, SR_Damage_Modded_Telescopic_FrostConverter, SR_Damage_Unique_PlanetKiller
- NPC-only (26): Weapon_AdvertisingBot_SoundWaves_NPC, Weapon_FrostScythe_Ally_NPC, Weapon_FrostScythe_NPC, Weapon_ImpactHammer_NPC, Weapon_ImpactHammer_Rift_T4_NPC, Weapon_PlasmaCutter_NPC, Weapon_PulseHammer_NPC, Weapon_PulseHammer_T2_NPC, Weapon_PulseHammer_WhamBam_NPC, Weapon_SPCL_Minigun_BOSS_NPC, Weapon_SPCL_Minigun_T4_NPC, Weapon_SPCL_Minigun_T5_NPC, Weapon_SentryTurret_BASE, Weapon_T0_SentryTurret_NPC, Weapon_T1_SentryTurret_NPC, Weapon_T2_SentryTurret_NPC, Weapon_T3_ShockTurret_NPC, Weapon_T4_Turret_LMG_Left, Weapon_T4_Turret_LMG_Right, Weapon_T5_SentryTurret_NPC, Weapon_T5_Shock_ChargeUp_NPC, Weapon_TossballBlocker_NPC, Weapon_TossballStick_NPC, Weapon_TremorCleaver_NPC, Weapon_TremorCleaver_NPC_Invisible, Weapon_VortexMaul_NPC

### 1.7 Per-weapon stats: where the numbers live, and their spread

Every weapon is fully defined in its own blueprint (`Weapon_*_C` class defaults), plus a few data assets it points to. There is no data table keyed by weapon and no formula in the assets: each number is a plain member on one of these objects. Nothing needs the running game.

**How a number is found.** The weapon's class defaults hold item-level values and three references. `PrimaryMode` (and `SecondaryMode`) points to a mode subobject stored inside the weapon's own asset; `AmmoPool` points to a pool subobject; the mode points to separate data assets (`Recoil`, `InstantHitData`, `ProjectileClass`). A modded or unique weapon is a child class (`Super` in the class export) that stores only what it changes, so a value is read from the weapon's own subobject first, then its parent's subobjects, then the class defaults of the mode class (`FireMode_LongGun` and so on) and its template. A member that no layer stores equals a native default that no asset states, and is reported as null.

| Stats | Object | Class and member (H) | Asset kind (A) |
|---|---|---|---|
| `weapon_category`, `item_rarity`, `item_tier`, `item_level`, `weight`, `base_value`, `skill`, `grip_style`, `equip_time`, `unequip_time`, `move_mult_*`, `sprint_to_fire_time`, `is_gadget_weapon` | the weapon's class defaults | `UWeapon` (39596) and its parent `UItem` (26936) | `Weapon_*` blueprint, `Default__Weapon_*_C` |
| `mode_class`, `fire_mode`, `shot_time`, `ads_shot_time`, `last_shot_shot_time`, `burst_shot_times`, `shots_per_burst`, `burst_duration`, `post_burst_delay`, `pellets_per_shot` (`ShotsPerShot`), `ammo_per_shot`, `requires_rechamber`, `rechamber_time`, `ads_rechamber_time`, `max_penetrations` | the primary mode subobject | `UFireMode` (22421; `ShotTime` at 22439) | `FireMode_*_C` subobject inside the weapon blueprint; class defaults in `WeaponModes/Variants/FireMode_*` |
| `charge_max` (`AmmoMaxCharge`), `charge_fire_threshold`, `charge_delay`, `charge_duration`, `charge_build_up_time`, `charge_level_count` (`ChargeLevels`), `charge_bonus_shot_tiers` (`BonusShotsByChargeProgress`), `allow_ramping`, `ramp_min_duration`, `allow_build_up` | the primary mode subobject | `UFireMode` (22421 block) | same |
| `damage`, `damage_type`, `damage_type_stacks`, `weak_spot_multiplier`, `crit_multiplier`, `armor_penetration`, `inner_radius`, `outer_radius`, `melee_attack_type`, `hit_reaction` | `DamageDescription` on the primary mode | `FDamageDescription` (2687), member of `UWeaponMode` (40185) | same (melee modes too) |
| `max_effective_range`, `max_range`, `spread`, `move_spread_penalty`, `fine_aim_spread_reduction`, `bloom_*`, `max_bloom`, `sway` | the primary mode subobject | `URangedMode` (34534) | same |
| `delivery`, `projectile_class`, `instant_hit_data` | the primary mode: `InstantHitData` set means hitscan, `ProjectileClass` set means projectile. No weapon uses `UBeamMode`, so there is no beam value | `UFireMode` (22421 block) | `*_InstantHitData` and `Projectile_*` assets under `Ammo/AmmoTypes` |
| `recoil_*` | a `RecoilData` asset named by the mode's `Recoil` | `URecoilData` (34701) | `Recoil_*` data asset beside the weapon |
| `melee_animation_speed`, `melee_swing_time` (`ApproximateSwingTime`), `melee_max_chain_swings`, `melee_hold_duration` | the melee mode subobject; swing time is usually a class default of `MeleeMode_Light` (0.55) or `_Heavy` (0.95) | `UMeleeMode` (28969) | `MeleeMode_*_C` |
| `magazine_size` (`PoolSize`, meaning unconfirmed), `reload_time`, `empty_reload_time`, `reload_type`, `ammo_class` | the ammo pool subobject | `UStandardAmmoPool` (37063), `UAmmoPoolBase` (14574; reload members at 14579 to 14587) | `StandardAmmoPool` subobject; the ammo class is a blueprint under `Ammo/AmmoTypes` |
| `secondary_*` | the secondary mode subobject | `UWeapon.SecondaryMode` | same as the primary |
| `shots_per_second`, `rounds_per_minute`, `nominal_dps` | derived: 1 / `shot_time`, 60 / `shot_time`, `damage` times shots per second. Ignores bursts, pellets, charge, reload and falloff, so it is a rough size, not a damage figure | n/a | n/a |

What the assets do not hold: mods change numbers only through the modded child classes above (the extra stat modifiers a mod applies through `WeaponStatModifiers` and the RPG stat system were not extracted), and the real effect of `PoolSize`, `ShotsPerBurst` of 1 versus 0, and the `999`, `1e+06` and `2e+06` sentinels in `max_penetrations`, `melee_max_chain_swings`, `max_effective_range`, `max_range` (they read as "unlimited") is by inference.

#### Spread of each stat across the game's weapons

Over the 278 non-NPC weapon classes (the 275 player-side classes plus the two unarmed ones and the abstract base), counting only weapons that have a value for the stat (a stat the assets omit is null; the table says how many have one). Values are as stored; times are in seconds.

| Stat | Weapons with a value | Min | Median | Max |
|---|---|---|---|---|
| `item_level` | 150 of 278 | 2 | 2 | 4 |
| `weight` | 177 of 278 | 1 | 3 | 5 |
| `base_value` | 275 of 278 | 100 | 1000 | 15000 |
| `equip_time` | 233 of 278 | 0.1 | 0.4 | 0.8 |
| `unequip_time` | 190 of 278 | 0.35 | 0.66 | 0.83 |
| `move_mult_hip` | 211 of 278 | 0.5 | 1 | 1 |
| `move_mult_ads` | 210 of 278 | 0.75 | 1 | 1 |
| `move_mult_sprint` | 210 of 278 | 0.75 | 1 | 1 |
| `sprint_to_fire_time` | 122 of 278 | 0.166 | 0.166 | 0.233 |
| `shot_time` | 209 of 278 | 0.07 | 0.166 | 3 |
| `ads_shot_time` | 11 of 278 | 0.133 | 0.133 | 0.133 |
| `last_shot_shot_time` | 42 of 278 | 0.1 | 0.3 | 0.533 |
| `shots_per_burst` | 149 of 278 | 1 | 2 | 4 |
| `burst_duration` | 186 of 278 | 0 | 0 | 0.3 |
| `post_burst_delay` | 168 of 278 | 0 | 0.05 | 0.25 |
| `pellets_per_shot` | 25 of 278 | 1 | 8 | 8 |
| `ammo_per_shot` | 73 of 278 | 2 | 4 | 111 |
| `rechamber_time` | 75 of 278 | 0 | 0.133 | 1.8 |
| `ads_rechamber_time` | 12 of 278 | 0.1 | 0.483 | 0.483 |
| `charge_max` | 48 of 278 | 3 | 4 | 111 |
| `charge_fire_threshold` | 2 of 278 | 1 | 1 | 1 |
| `charge_delay` | 54 of 278 | 0 | 0.25 | 0.25 |
| `charge_duration` | 31 of 278 | 0.5 | 1.25 | 3 |
| `charge_build_up_time` | 25 of 278 | 1 | 1 | 1 |
| `charge_level_count` | 80 of 278 | 3 | 3 | 4 |
| `charge_bonus_shot_tiers` | 60 of 278 | 0 | 2 | 4 |
| `ramp_min_duration` | 1 of 278 | 0 | 0 | 0 |
| `damage` | 277 of 278 | 1 | 29 | 999 |
| `damage_type_stacks` | 275 of 278 | 0 | 7 | 60 |
| `weak_spot_multiplier` | 277 of 278 | 1 | 1.1 | 2.1 |
| `crit_multiplier` | 277 of 278 | 2 | 2 | 2 |
| `armor_penetration` | 1 of 278 | 1 | 1 | 1 |
| `inner_radius` | 18 of 278 | 50 | 50 | 100 |
| `outer_radius` | 18 of 278 | 450 | 600 | 800 |
| `max_penetrations` | 85 of 278 | 2 | 2 | 999 |
| `max_effective_range` | 209 of 278 | 560 | 1500 | 1e+06 |
| `max_range` | 209 of 278 | 10000 | 20000 | 2e+06 |
| `spread` | 208 of 278 | 0.75 | 1.5 | 6 |
| `move_spread_penalty` | 209 of 278 | 0 | 0.938 | 1.75 |
| `fine_aim_spread_reduction` | 209 of 278 | 0 | 4.25 | 100 |
| `bloom_per_shot_percent` | 202 of 278 | 0.25 | 0.9 | 1 |
| `max_bloom` | 207 of 278 | -2 | 3 | 6 |
| `bloom_decay_time` | 208 of 278 | 0.0001 | 0.3 | 0.82 |
| `sway` | 209 of 278 | 0.025 | 0.15 | 0.75 |
| `recoil_speed_multiplier` | 208 of 278 | 0.4 | 0.75 | 1.5 |
| `recoil_hipfire_scalar` | 91 of 278 | 0.1 | 1.5 | 5 |
| `recoil_fully_aimed_scalar` | 104 of 278 | 0.1 | 0.75 | 1.5 |
| `recoil_shot_decay_rate` | 202 of 278 | 0.02 | 0.167 | 2 |
| `melee_animation_speed` | 68 of 278 | 0.85 | 1 | 1 |
| `melee_swing_time` | 68 of 278 | 0.55 | 0.55 | 0.95 |
| `melee_max_chain_swings` | 29 of 278 | 2 | 2 | 999 |
| `magazine_size` | 199 of 278 | 1 | 30 | 333 |
| `reload_time` | 207 of 278 | 1.2 | 2.7 | 6 |
| `empty_reload_time` | 173 of 278 | 1.2 | 3 | 6 |
| `secondary_shot_time` | 16 of 278 | 0.05 | 0.16 | 0.16 |
| `shots_per_second` | 209 of 278 | 0.3333 | 6.0241 | 14.2857 |
| `rounds_per_minute` | 209 of 278 | 20 | 361.446 | 857.143 |
| `nominal_dps` | 209 of 278 | 6.0241 | 228.916 | 708.154 |

#### Spread by family

Each cell is the smallest and largest value among the family's weapons (a single number when they agree, `-` when none has one). All 36 player-side families and every other stat are in the machine-readable table; this table shows the stats most likely to feed a trigger formula. The family column of the pipeline's output is the blueprint directory, so a one-weapon family is that weapon's own values.

| Family | `shot_time` | `shots_per_burst` | `damage` | `nominal_dps` | `magazine_size` | `reload_time` | `spread` | `recoil_speed_multiplier` | `melee_swing_time` | `weight` |
|---|---|---|---|---|---|---|---|---|---|---|
| `Class_AR/LongBurst` | 0.075 | 2 | 16 to 20 | 213.333 to 266.667 | 30 | 1.8 | 1.5 | 1 | - | - |
| `Class_AR/Mobility` | 0.085 | - | 18 to 29 | 211.765 to 341.176 | 30 | 2 | 1.75 | 1 | - | - |
| `Class_AR/Standard` | 0.1 | 1 | 25 to 29 | 250 to 290 | 100 | 3 | 1.25 | 1 | - | - |
| `Class_LMG/LMG_FastHeat` | 0.125 to 0.1625 | 2 | 18 to 22 | 135.385 to 144 | 90 to 100 | 4.71 to 6 | 3.5 | 0.75 | - | 5 |
| `Class_LMG/LMG_LightBurst` | 0.166 | - | 40 | 240.964 | 21 | 2 | 2.5 | 1 | - | 5 |
| `Class_LMG/LMG_Slowbeam` | 0.075 | 1 | 16 to 19 | 213.333 to 253.333 | 100 | 4.5 | 3 | 1 | - | 5 |
| `Class_LNCH/LockOn` | 0.683 | 2 | 145 | 212.299 | 2 to 96 | 5 | 1.5 | 1 | - | - |
| `Class_LNCH/Multi` | 0.233 | - | 165 | 708.154 | 4 | 2.5 | 1.5 | 0.4 | - | - |
| `Class_MELEE/MeleeHvy` | - | - | 52 to 110 | - | 4 | - | - | - | 0.95 | 3 |
| `Class_MELEE/MeleeLt` | - | - | 17 to 36 | - | - | - | - | - | 0.55 | 1.5 |
| `Class_MR/Frontline` | 0.23 | - | 4 to 46 | 17.3913 to 200 | 20 | 2 | 3 | 0.6 | - | 3 |
| `Class_MR/Standard` | 0.23 | 2 | 55 | 239.13 | 100 | 3.3 | 2.5 | 0.6 | - | 3 |
| `Class_MR/Tactical` | 0.13 | 1 | 30 to 46 | 230.769 to 353.846 | - | 1.52 | 1.5 | 0.6 | - | 3 |
| `Class_PI/Burst` | 0.083 | - | 18 to 19 | 216.868 to 228.916 | 24 to 33 | 1.5 | 1.5 | 1 | - | 1 |
| `Class_PI/Goo` | 0.166 | 4 | 28 | 168.675 | 32 | 2.97 | 1.25 | 0.4 | - | 1 |
| `Class_PI/LongShot` | 0.4 | 2 | 53 | 132.5 | 6 | 3.4 | 1 | 1 | - | 1 |
| `Class_PI/Plasma` | 0.13 | 1 | 28 | 215.385 | 66 | 1.5 | 0.75 | 0.6 | - | 1 |
| `Class_PI/Rift` | 0.166 | - | 40 | 240.964 | - | - | - | - | - | 1 |
| `Class_PI/Rocket` | 0.333 | - | 140 to 160 | 420.42 to 480.481 | 1 | 1.8 | 1.5 | 0.6 | - | 1 |
| `Class_PI/Standard` | 0.17 to 0.21 | - | 19 to 24 | 90.4762 to 141.177 | 16 | 1.2 | 1 | 0.4 | - | 1 |
| `Class_PI/Versatile` | 0.1 | 2 | 10 to 39 | 100 to 390 | 8 | 2.3 | 1 to 3 | 0.4 | - | 1 |
| `Class_SG/Fullauto` | 0.15 | 1 | 27 | 180 | 48 | 4.5 | 3.75 | 1 | - | - |
| `Class_SG/Pump` | 0.3 | 2 | 22 to 24 | 73.3333 to 80 | 6 | 2.16 | 2.5 | 1 | - | - |
| `Class_SG/Semiauto` | 0.25 to 0.4 | 1 | 15 to 54 | 37.5 to 216 | 3 | 3.5 | 2.25 to 3.25 | 1 | - | 2 |
| `Class_SMG/HeavyBurst` | 0.07 to 0.4 | 4 | 11 to 22 | 55 to 257.143 | 12 to 40 | 1.72 | 1.5 | 0.4 | - | - |
| `Class_SMG/TriBolt` | 0.1 | 1 | 5 to 26 | 50 to 260 | 50 to 99 | 2.58 | 1.33 | 1 | - | - |
| `Class_SMG/WildSpray` | 0.07 | 2 | 21 to 22 | 300 to 314.286 | 53 | 2.7 | 1.25 | 0.4 | - | - |
| `Class_SPCL/Armageddon` | 0.683 | 2 | 5 | 7.3206 | 72 | 5 | 3 | 1 | - | - |
| `Class_SPCL/BigBang` | 3 | 2 | 999 | 333 | 2 | 5 | 1.5 | 1 | - | - |
| `Class_SPCL/DanceSaber` | - | - | 21 | - | - | - | - | - | 0.95 | - |
| `Class_SPCL/Minigun` | 0.133 | - | 29 | 218.045 | - | - | 2 | 1.5 | - | 5 |
| `Class_SPCL/PopupGun` | 0.4 | 1 | 5 | 12.5 | 3 | 3.5 | 3.25 | 1 | - | 2 |
| `Class_SPCL/ShrinkRay` | 0.166 | 4 | 1 | 6.0241 | 333 | 1.2 | 1.25 | 0.4 | - | 1 |
| `Class_SPCL/Spinbeam` | 0.16 | - | 16 | 100 | 100 | 5.6 | 0.75 | 1.5 | - | 5 |
| `Class_SR/Accurate` | 0.166 | - | 45 to 55 | 271.084 to 331.325 | 5 | 2.71 | 6 | 0.6 | - | 3 |
| `Class_SR/Damage` | 0.25 | 2 | 65 | 260 | 66 | 5 | 6 | 0.6 | - | 3 |
| `Unarmed` | - | - | 20 | - | - | - | - | - | 0.55 | - |

#### The pipeline

Everything above comes from a rerunnable script, not from hand reading. Game-specific knowledge sits in one file, `tools/weapon-stats-fields.json` (asset patterns, how to tell a weapon, the stat names with their source object and member path, derived stats, and the single inferred default). `tools/weapon-stats.py` (standard library only) reads the extracted JSON, follows class parents, subobjects and references, applies the map and writes `weapon_stats.json`: one entry per weapon class with its name string id pair, class, package, family, tier, an `npc` flag, and every stat as `{value, source: {asset, object, member}}`. A stat that no asset stores is null, except where the map's `assumed_default` fills it (only `fire_mode` for the 70 automatic weapons, marked `assumed_default` in its source). The file is derived from game data: keep it local (it is written under `.recon/`, which git ignores).

End to end, with the .NET 10 SDK, the game and a `.usmap`:

```
python3 tools/weapon-stats.py run \
  --extractor "dotnet run -c Release --project tools/extract-data --" \
  --game "C:/Program Files (x86)/Steam/steamapps/common/TheOuterWorlds2" \
  --usmap "<path to the game's .usmap>" \
  --assets /tmp/ow2-assets --out .recon/data/weapon_stats.json
```

`run` extracts every pattern in the map, builds the table and prints the summary tables. The steps also run alone: `extract` (the extractor, with the patterns), `build --assets DIR --out FILE` (no game needed, only extracted JSON), and `summary --stats FILE --columns shot_time,damage`. When the extractor cannot run where the table is built, run it on the game machine with `tools/extract-data` and the map's `extract.patterns`, then copy the folder over and use `build`. To adapt it to another Unreal game, edit `weapon.type_regex`, the patterns and the stat paths in the map; no code changes. Tests: `python3 -m unittest discover -s tools/tests -p "test_weapon_stats.py"`, against invented fixture JSON.

## 2. Everything else the player uses

"Signal" is the class and member that tells you the thing is happening. *Poll* means a getter, property or array that the 250 ms poll could read (none of them is read today unless the "Today" column says so). *Delegate only* means the header shows an event and no state.

### 2.1 Gadgets

Six gadget classes derive from `UGadget` (H: 22761). The player holds one in `UEquipmentComponent.EquippedGadget` (H: 21939), with `GadgetSlots` and `PassiveGadgets` arrays. Common signals: `UEquipmentComponent.IsGadgetActivated()` (H: 21990, poll), `OnGadgetActivate` / `OnGadgetDeactivate` (delegates carrying an `FGameplayTag`). Each gadget has `bDeactivateOnInputRelease`, `MaxActiveDuration`, `CooldownTime`, `ActivationCost` and an energy cost (A: gadget assets).

| Gadget (blueprint) | Native parent | How it reports being active | Today | Status |
|---|---|---|---|---|
| `Gadget_Xray` (N-ray scanner; H: 22847) | `UGadgetXray` | `UEquipmentComponent.IsUsingNRayScanner()` (H: 21988, poll); D: `Spell_Gadget_NrayScanner_C` exists | `IsUsingNRayScanner` drives light bar state `NRayScanner` (`game.lua group_lightbar`) | covered, not seen in play |
| `Gadget_Shield` (shield projector; H: 22831) | `UGadgetShield` | `IsGadgetActivated()` plus the equipped gadget's class chain containing `Gadget_Shield`; `OnShieldHealthChanged` (delegate); A: starting shield 350, max active 15 s | light bar `ShieldProjector` when `IsGadgetActivated` and the chain matches | covered, not seen in play |
| `Gadget_TTD` (tactical time dilation device; H: 22841) | `UGadgetTTD` | `UTacticalTimeDilationComponent.IsTTDActive()` (H: 38353, poll); also `GetMeter()` (H: 38356), `GetMeterMax()`, delegates `TacticalTimeDilationStarted/Ended/MeterChange` | light bar `TacticleTimeDilation` from `IsTTDActive`; the meter is not read | covered, confirmed in play (light bar); the meter is not covered |
| `Gadget_Dematerializer` (H: 22794) | `UGadgetDematerializer` | `IsGadgetActivated()`; `EDematerializerState` (Idle, HolsteringWeapon, WaitingForAnimations) on the delegate `OnStateChanged`; the gadget equips `Weapon_PI_Dematerializer_Base` | nothing for the gadget; the equipped weapon is mapped as `Charge` | partly covered (trigger by accident, no light) |
| `Gadget_DoubleJump` (multi-jump) | `UGadget` (blueprint only) | `IsGadgetActivated()`; A: `ActivateTime` 0.83, energy cost 2 | none | not covered |
| `Gadget_RiftDevice` | `UGadget` (blueprint only) | `IsGadgetActivated()`; same numbers as multi-jump | none | not covered |

There is no light bar state for the last three in the game's data. The game's own light bar subsystem binds `OnGadgetActivated` / `OnGadgetDeactivated(FGameplayTag)` (H: ArkansasLightBar.hpp), so the data's gadget states are tied to gadget tags the headers do not list.

### 2.2 Throwables, grenades, med kit, inhaler

| Item | Signal | Today | Status |
|---|---|---|---|
| Throwables (`UThrowable`, H: 38581) | `UEquipmentComponent.EquippedThrowable` (H: 21943), `CurrentThrowable`, `OverrideThrowable`, `ThrowableSlots` (poll); `UThrowable.bCookable`, `ThrowableType` tag, `GetRadius()`; `UThrowableAnimInstance.bThrowStateMachineInProgress`, `bThrowLoopAnimationRequested`, `bThrowCancelRequested` (H: 38626, poll; the instance is `UCharacterAnimInstance.ThrowableAnimInstance`, H: 17723) | none; a thrown item holsters the weapon, so the weapon triggers release by the holster path | not covered |
| Grenade classes (10 blueprints under `Blueprints/Throwables/Grenade`): explosive, explosive volatile, biomass, frost, gas, gloop, plasma, praetor storm, shock, zyranium | as above; `UThrowable.DamageDescription` carries the damage type (H: 38581 block). SDK dump has `Grenade_BioMass`, `_Explosive`, `_Frost`, `_Gas`, `_Gloop`, `_Plasma`, `_Shock`, `_Zyranium`; the pak listing adds the other two | none | not covered |
| Distraction device, concussive mine | crafting recipes exist (`Recipe_Throwable_DistractionDevice`, `_ConcussiveMine`); mines are traps (`Trap_Mine_Concussive_Player_BP`, `Trap_Mine_BP`); `Throwable_AlarmDistraction` is a blueprint | none | not covered |
| Med kit / inhaler | `UMedKitComponent` (H: 28870): `GetCurrentToxicity()` (H: 28912, poll), `ToxicityMeterChange`, `OnToxicityCrash`, `OnToxicityCrashEnd` (delegates); `UEquipmentComponent.OnMedKitUsedDelegate` (H: 21926, delegate); `MedKitConsumableSlots` (H: 21928, poll); `UInhalerChargeItem` (H: 26019). Light bar state `MedKit` (rainbow, 0.2 s) | none | the use itself: cannot be covered with reflected state; the toxicity level and crash: not covered |
| Food, drink, drugs | `UConsumableItem` use; drugs are inhaler items (`Blueprints/Item/Inhaler/Drug`, 16 files; `Primers`, 49 files) | none | cannot be covered with reflected state (use is an event) |

### 2.3 Movement and combat actions

| Action | Signal | Today | Status |
|---|---|---|---|
| Melee block and perfect block | `UBlockComponent.bBlocking` (H: 16883, poll; reached from `AIndianaCharacter.BlockComponent`, H: 9722, D: property seen); `UCharacterAnimInstance.bIsBlocking` (H: 17727); delegates `OnBlockStart/Stop/Hit`; `EWeaponState::Blocking` = 21, `EWeaponEvent::Block` = 34, `PerfectBlock` = 55; `EUnlockAbility::PerfectBlock` | none | not covered |
| Parry / counter attack | `EWeaponEvent::CounterAttack` = 29, `EMeleeAction::CounterAttack` = 10 (events); force feedback `MeleeSwing`/`MeleeSwingHeavy` on it | game rumble only | cannot be covered with reflected state for triggers; rumble comes from the game |
| Dodge | `UFPVAnimInstance.bIsDodging` (H: 22191, poll); `AIndianaPlayerCharacter.OnDodged(movement, EDodgeDirection)` (H: 10141, delegate); `PerfectDodgeTime` (H: 10001); `UDodgeSkill` (H: 21005) | none | not covered |
| Sprint | `UPlayerTPVAnimInstance.IsSprinting()` (H: 33359, poll; third-person only); weapon delegates `OnOwnerStartedSprinting` / `OnOwnerStoppedSprinting`; `SprintStaminaDrainRate` on the movement component; `UStaminaComponent` (H: 37038) with `GetValue`, `GetNormalizedValue` | none | not covered |
| Landing and falling | `OnJumpLanded(movement, FallDistance)` (H: 10134, delegate); `UTPVAnimInstance.bMovementStateIsInAir` (H: 37940, poll) | none | landing: cannot be covered with reflected state; in-air: not covered |
| Climb, vault, mantle | `AIndianaCharacter.IsDoingParkour()` (H: 9838, poll), `IsDoingParkourVault()`, `IsDoingParkourMantle()`; `OnStartClimb`/`OnStopClimb` on the equipment component | none | not covered |
| Crouch and cover | `UWeaponAnimInstance.bIsCrouching` (H: 39828), `UTPVAnimInstance.bIsCrouchingInCover` (H: 37917) | none | not covered |
| Fine aim (ADS) | `UWeapon.IsFullyAimed()` (H: 39752), `UWeaponAnimInstance.bIsFineAiming` (H: 39830); delegates `FineAimStartedDelegate` etc. | none (the left trigger is always off) | not covered |
| Quick melee | `UWeapon.CanQuickMelee()`; four `QuickMeleeData` assets for the player (handgun, heavy weapon, long gun, stealth) | none | cannot be covered with reflected state (event) |
| Melee power attack and sweep | `EMeleeAction::WindUpPower`/`PowerAttack`/`WindUpSweep`/`SweepAttack`, `EWeaponState::MeleeCharging` = 17, `UWeaponMode.IsCharging()` (H: 40204, poll), `IsIdle()` | none | not covered |
| Reload, holster, empty | `UWeapon.IsReloading/IsHolstered/IsEmptyAndNeedsReload` | all three read; fire trigger released on empty | covered, not seen in play |
| Rechamber | `UWeapon.IsRechambering()` (H: 39748) | fire trigger released while cycling, for cycles of 0.75 s or more (T33, not yet played) | covered in part |
| Charge level | `UWeapon.GetBuildUpRatio()` (H: 39772); `UWeaponMode.IsCharging()`; `UFireMode.ChargeLevels` | none | not covered |
| Ammo count | `UWeapon.GetCurrentAmmoCount()` (H: 39770), `UWeaponAnimInstance.bIsAmmoPoolEmpty` (H: 39833) | only the empty-and-needs-reload test | partly covered (no low-ammo state) |

### 2.4 Lock-picking, hacking, vehicles, companions, stealth

| Item | Signal found | Today | Status |
|---|---|---|---|
| Lock-picking | `ULockpickSkill` (H: 28213, an empty skill class); `UStealthComponent.OnLockpickStarted(AActor*)` (H: 37585, delegate); props `Prop_Lockpick`, animation proxies `APD_RPGInteractable_*Lockpick`; setting `ESetting::SimplifiedLockpickHacking`. No minigame widget or state class was found in the headers. | none | cannot be covered with reflected state |
| Hacking | `UHackSkill` (H: 24136), `UHackableComponent.OnHackingCompleted(FGameplayTag)` (H: 24143), `UStealthComponent.OnTerminalHackStarted` (H: 37579) (delegates); `UHackEvent`; hacked auto-mech status effects `SE_Hacking_*`; prop `Prop_TerminalHack` | none | cannot be covered with reflected state |
| Vehicles | none found: no vehicle class in the headers or the listing beyond physics materials and an AI team named "Rifted Rovers" | none | not applicable |
| Turrets | `Weapon_SentryTurret_BASE`, `Weapon_T1_SentryTurret_NPC` and the `NPC/SentryTurret` family are enemy weapons; no player-operated turret was found | none | not applicable |
| Companion abilities | `UCompanionAbility` (H: 18505: `Name`, `Cooldown`, `CooldownDrainTime`, `MaxChargeCount`) and `UCompanionAbilityData`; named subclasses `UAzaCompanionAbility`, `UInezCompanionAbility` and two Inez creature variants; `CompanionAbility_Camera_Shake`. No getter for "ability active" or "ready" was found. ESettings 90-93 (`CompanionAttack`, `CompanionFollow`, `CompanionOneSpecialAbility`, `CompanionTwoSpecialAbility`) | none | cannot be covered with reflected state |
| Stealth and detection | `UStealthComponent` (H: 37571): `DetectionLevelChangedDelegate(Old, New)` with `EDetectionLevel` Hidden, Caution, Detected (delegate); `OnStealthChanged(bool)`; `AIndianaPlayerCharacter.OnDetected/OnUndetected`, `OnPlayerStealthEnteredBP`; setting `DisguiseMeter`; `bIsInCombat` and `AOwBaseCharacter.IsInCombat()` (H: 10999, poll) | none | combat: not covered; stealth level: cannot be covered with reflected state |
| Conversation and cinematic | `UFPVAnimInstance.bIsInConversation` (H: 22208, poll); `OnCinematicModeChange(bool)` (delegate); `UArkansasAdaptiveTriggerSubsystem.OnGamePauseChanged` (the game's own release) | was never read (T33 reads the conversation and cinematic flags, and T37 keeps `bIsInConversation` out of `snap.paused`; see `docs/lua-mod.md`, "Pause and conversations") | covered for conversations and cutscenes (T33) through `bIsInPlayerConversation`, `bIsInTerminalConversation` and the cinematic flag; `bIsInConversation` is set in ordinary play and no longer pauses (T37); whether the other two follow a real conversation is not yet played; pause menus not covered (gap 1) |

## 3. Things that happen to the player

### 3.1 Damage types against the light bar's colours

`DamageLightBarData` has seven colours (A: `ArkansasLightBar_DA`), one per `EIndianaDamageType` value plus `Invalid`. The mod loads them into its tables (`datatables.lua`, `datafile.lua`) and **never uses them**: no code path turns a damage event into a flash. The game's own subsystem uses `OnPlayerTakeDamage(const FCauseDamageInfo&)` (H: ArkansasLightBar.hpp), a delegate; nothing about the last damage is held in a pollable property of the player (the health component has `GetLastHitInstigator()` and `OnDamageTaken(const AActor*)`, the latter a delegate).

| `EIndianaDamageType` | Value | Light bar colour (hex) | Linked status effects (A, H) | Today | Status |
|---|---|---|---|---|---|
| Physical | 0 | D84044 (red) | `SE_Bleed` | colour loaded, unused | not covered |
| Plasma | 1 | FF7200 (orange) | `SE_DamageType_Plasma_Burn`, `_Burn_Player`, `_Burn_Immune` | same | not covered |
| Shock | 2 | CAA1EE (lilac) | `SE_DamageType_Shock_Electrocuted`, `_Paralyzed` (and `_Player` variants) | same | not covered |
| Corrosion | 3 | 52FF00 (green) | `SE_DamageType_Corrosion_Dissolved`, `_Vulnerable` | same | not covered |
| NRay | 4 | 7600B9 (purple) | `SE_NRayDiated` (HUD visual) | same | not covered |
| Frost | 5 | 77FDFF (cyan) | `SE_DamageType_Frost_Chilled`, `_Frozen` (and `_Player` variants) | same | not covered |
| Invalid | 7 | FFFFFF | none | same | not covered |
| Count | 6 | no colour (enum terminator) | none | n/a | n/a |

There are six damage-type blueprint classes beside the base (A: `Blueprints/DamageTypes`: Physical, Plasma, Shock, Corrosion, NRay, Frost). Weapons carry a type (`UWeaponAnimInstance.PrimaryDamageType`, `SecondaryDamageType`, H: 39826; `UWeaponMode.GetPrimaryDamageTypeEnum()`), which is the type the player *deals*, not the type the player *takes*.

### 3.2 Status effects and hazards

116 native status-effect classes derive from `UStatusEffect` (H: 37270; fields include `StatusEffectTags`, `bIsHostile`, `bIsElemental`, durations). The player's active effects live in `UStatusEffectManagerComponent` (H: 37357): `GetStatusEffectStackCount(class)` and `BPHasStatusEffect(class)` are pollable; `OnAddStatusEffectBP` and `OnRemoveStatusEffectBP` are delegates. The HUD has visuals for 54 effects (`StatusEffectUIVisuals_*`: 23 `SE_*` conditions, 18 perks, 4 flaws, 3 item effects, 2 traits, 2 abilities, 2 named story effects). The ones that could drive a light or a rumble:

| Item | Signal | Today | Status |
|---|---|---|---|
| Zyranium poisoning (light and heavy) | Light bar state `ZyraniumPoisoning` (two-state cycle). Status effects `SE_ZyraniumPosioning_Light` / `_Heavy` (sic), `SE_Zyranium_Hazard_Damage`, `SE_Zyranium_Overcharged`, `SE_Zyranium_PP`. Pollable proxy: `UHealthComponent.GetNormalizedRadToxicity()` (H: 24348), `GetRadToxicity()`, `bDeathAtMaxRadToxicity`. The game's trigger: `AIndianaCharacter.OnHazardOccupancyChange(Character, bInside, EZyraniumType)` (H: 9764, delegate) | none | poisoning: not covered (a rad-toxicity poll is a candidate, unverified that it is the same quantity); entering the hazard: cannot be covered with reflected state |
| Zyranium proximity | Light bar state `ZyraniumProximity`; `AHazard.ZyraniumType` (H: 9090 block; `EZyraniumType` None, Light, Heavy), `AHazard.bEnabled` | none | cannot be covered with reflected state; distance is not exposed |
| Hazards in general | `AHazard` (H: 9090) with `HazardEffect`, `OnHazardEnabled/Disabled` delegates; `AHazardSource`; gas, plasma and shock grenade hazards (`Hazard_Sound_*`); `bPreventedByShieldGadget` | none | cannot be covered with reflected state |
| Burning, chilled, frozen, shocked, paralysed, dissolved, bleeding | The `SE_*` effects named in 3.1, polled by class with `GetStatusEffectStackCount`; classes are blueprints, so the poll needs each class by path | none | not covered |
| Other HUD effects: marked, confused, frightened, camouflaged, taunt, goaded, stun, webbed, heal, vulnerable | the same | none | not covered |
| Shield (armour shield) breaking or recharging | `UHealthComponent.GetNormalizedShieldHealth()` (H: 24347, poll), `GetShieldHealth()`; `OnShieldHealthChanged` (delegate); `UGadgetShield.OnShieldHealthChanged` | none | not covered (no game data defines a colour) |
| Low health, temporary health | `GetNormalizedHealth()` (H: 24349, poll), `GetNormalizedTempHealth()`; delegates `OnHealthChanged`, `OnTempHealthChanged` | none | not covered (no game data defines a state) |
| Downed, dying, dead | `UHealthComponent.GetStateOfBeing()` (H: 24339): Healthy 0, GoingDown 1, Downed 2, Dying 3, Dead 4 | `>= 2` releases both triggers | covered, not seen in play |
| Revive | `GetBeingRevived()`, `GetInvolvedInRevive()`; the game's `OnPlayerRevive` (delegate) | released triggers return when the state returns to Healthy | partly covered (no revive-in-progress feedback) |
| Level up, quest update | `UCharacterInfoComponent.OnLevelChanged` (H: 18179, delegate); `ULevelUpNotificationWidget`; quest widget animation `QuestUpdated` | none | cannot be covered with reflected state |

## 4. The game's own force feedback

Twelve `ForceFeedbackEffect` assets (A: `Blueprints/Player/ForceFeedback/`; the ticket said eleven but its own list names twelve), plus the `AdaptiveTriggers` folder. Each has only `ChannelDetails` (one curve per entry, with four booleans for the left-large, left-small, right-large and right-small motors) and a `Duration`. No asset carries a device property beyond those four motor channels: nothing for triggers, the light bar, the speaker or a touch pad. Values are intensity 0 to 1.

| Effect | Duration (s) | Motors | Curve | Where used |
|---|---|---|---|---|
| `RangedShootLight` | 0.2 | left-small, right-small | 0.85 falling linearly to 0 | fire event of light weapons (22 effect objects) |
| `RangedShootMedium` | 0.2 | all four | 0.85 to 0 | fire event of medium weapons (42) |
| `RangedShootHeavy` | 0.2 | all four | 1.0 to 0 | fire event of heavy weapons (26) |
| `RangedChargeLoop` | 0.3 | left-small, right-small | one key: constant 0.15 | `EWeaponState::Charging` and `SpinningUp/Down`, looping (78) |
| `RangedChargeFull` | 0.3 | all four | one key: constant 0.15 | `EWeaponEvent::ChargeMax` (75) |
| `MeleeSwing` | 0.2 | left-small, right-small | 0.85 to 0 | light melee swing (28) |
| `MeleeSwingCharged` | 0.2 | left-small, right-small | 0.7 to 0 | `PowerAttackWindUp`, `SweepAttackWindUp` (14) |
| `MeleeSwingHeavy` | 0.38 | left-small, right-small | 0 at 0.094, 0.8 at 0.18, 0 at 0.38 | heavy melee swing (20) |
| `MeleeSwingSweep` | 0.3 | left-small, right-small | 0 at 0.05, 0.85 at 0.1, 0 at 0.3 | sweep attack (3) |
| `MeleeHitLight` | 0.2 | all four | 0.65 to 0 | quick melee and some attack events (59) |
| `MeleeHitHeavy` | 0.2 | all four | 0.85 to 0 | heavy quick melee (8) |
| `MeleeHitBlocked` | 0.2 | all four | 1.0 to 0 | `EWeaponEvent::Recoil` on melee weapons (7) |

How these reach the controller: the game plays them through the engine's force-feedback path, which on PC ends in `XInputSetState`; the DLL's `xinput1_4.dll` proxy receives those calls and renders them through the haptic actuators (`docs/architecture.md`). Nothing in the mod reads these assets, and none needs to be read for the rumble to work. They are in this document to show which events the game already rumbles for, and which it does not: the game has no effect for damage taken, dodge, landing, gadget use, med kit use, throwing, an explosion or a level-up. Whether it rumbles those some other way (camera shakes such as `BP_Camera_Shake_Grenade`, `CompanionAbility_Camera_Shake`, or `UPlayerController::PlayDynamicForceFeedback` from blueprints) cannot be told from the assets; see gap 7.

All twelve were read in the PC extract and the curve keys are linear. Of the 408 force-feedback event objects in the weapon visuals, `bCancelable` is set on none and `bLooping` on exactly the 78 `RangedChargeLoop` ones.

## 5. The game's settings that relate to the controller

### 5.1 `UIndianaGameUserSettings` members (H: 25134)

| Member | Type | Getter and setter (H) | `GameUserSettings.ini` key | Used by the mod |
|---|---|---|---|---|
| `bControllerAdaptiveTriggersEnabled` | bool (0x268) | `GetControllerAdaptiveTriggersEnabled` (25490), `Set...` (25374) | `bControllerAdaptiveTriggersEnabled` | no |
| `bControllerLightBarEnabled` | bool (0x280) | `GetControllerLightBarEnabled` (25485), `Set...` (25369) | `bControllerLightBarEnabled` | no |
| `bControllerRumbleEnabled` | bool (0x330) | `GetControllerRumbleEnabled` (25482), `Set...` (25366) | `bControllerRumbleEnabled` | no (the game may stop calling `XInputSetState` itself, which the proxy would then see as no rumble; not verified) |
| `ControllerSensitivity`, `ControllerADSSensitivity` | float | `Get/SetControllerSensitivity` (25481, 25365) | | n/a |
| `ControllerLeftInnerDeadZone`, `LeftOuterDeadZone`, `RightInnerDeadZone`, `RightOuterDeadZone` | float (0x348 to 0x354) | `Get/SetController...DeadZone` (25483 to 25487, 25367 to 25371) | | n/a |
| `bControllerAutoSprintEnabled`, `bControllerXAxisInverted`, `bControllerYAxisInverted` | bool | | | n/a |
| `GamepadLayout`, `StickLayout` | int32 (0x430, 0x434) | | | n/a |
| `CustomGamepadBindingSwaps` | map name to key | | | n/a |

No member has "vibration", "haptic" or "trigger strength" in its name. There is no setting for trigger strength, light bar brightness or haptic strength in the game. The `UArkansasLightBarSubsystem.SetLightBarEnabled(bool)` and the `D11.AdaptiveTriggers.StrengthScalar` console variable are not settings-menu items. D: the object `IndianaGameUserSettings_2147482548` exists in the Transient package in the gameplay dump, so the live object can be found by class.

### 5.2 `ESetting` values (H: Arkansas_enums.hpp 5490 to 5718; 226 values)

Controller-related, in numeric order: `InvertControllerY` 15, `ControllerSensitivity` 30, `RadialSensitivity` 29, `GamePadLayout` 54, `StickLayout` 55, `ControllerRumble` 110, `ControllerDeadZoneLeftInner` 176, `ControllerDeadZoneLeftOuter` 177, `ControllerDeadZoneRightInner` 178, `ControllerDeadZoneRightOuter` 179, `ControllerADSSensitivity` 184, `InvertControllerX` 186, `ControllerEnableAutoSprint` 187, `MagnetismStrength` 189, `AdhesionStrength` 190, `SnappingStrength` 191, `FrictionStrength` 192, **`EnableAdaptiveTriggers` 209, `EnableLightbar` 210** (the last two sit after `HardwareRayTracing` 208 and before `CrowdDensity` 211: they were added late). Also `SimplifiedLockpickHacking` 157 and `WeaponSelectAxis` 156.

### 5.3 How the settings menu lists them

A: `UI/Menus/SettingsMenu/CombinedSettingsList` (an `OwSettingsList`) and `Settings_1` (a `SettingsMenuData` with `SettingMap`, `SubcategoryMap`, `GamepadLayouts`, `DynamicOverrides`). The list has four categories (Audio, Control, Gameplay, UI). The Control category has three groups (toggles, mouse, controller). The controller group lists, in order: `InvertControllerX`, `InvertControllerY`, `AutoSprint`, `ControllerSensitivity`, a separator, `ControllerADSSensitivity`, `ControllerDeadZoneLeftInner`, `ControllerRumble`, `EnableAdaptiveTriggers`, `EnableLightbar`. The other three dead-zone settings have their own `ESetting` values and `Settings_1` entries but no entry of their own in this list (perhaps one combined entry; not verified). The `Settings_1` subcategory of all of them is `ControlsController`. `ControllerRumble`, `ControllerSensitivity`, the layouts, the dead zones and `ControllerEnableAutoSprint` have `PlatformOverrides` for Xbox and PS5 (different strings); `EnableAdaptiveTriggers` and `EnableLightbar` have none, and the list entry has no platform condition, so they appear on PC. Each setting has a name and a description string id (string table 1): rumble 3374 and 3375, adaptive triggers 6564 and 6565, light bar 6566 and 6567.

Other relevant settings: `UI/Menus/SettingsMenu/Subsystem/Control/TriggerLayout` and `BumperLayout` (which shoulder and trigger do what; relevant to the right and left trigger assumptions), `Subsystem/UISettings/GamepadGlyphSet`, `Subsystem/Gameplay/AimAssistEnabled`.

Facts for the settings design, not a design: the mod's `config.lua` is separate from these; today neither the three booleans nor `TriggerLayout` is read, so the game's own off switches do nothing to the mod's triggers or light bar.

## 6. Prioritised gaps

Order follows the owner's priorities: triggers, then rumble and haptics, then the light bar, then speaker candidates. Settings and the pause defect are first because they change what every other feature does. **Risk** is mainly the crash risk of a new read (see `docs/lua-mod.md`: every access gets a breadcrumb step and a denylist entry) and the chance that the signal does not behave as the header suggests. Every ticket below is a proposal; none is started.

### Triggers

| # | Gap | Evidence | Proposed ticket | Risk |
|---|---|---|---|---|
| 1 | *Partly closed (T33, `docs/lua-mod.md` "Pause and conversations"): conversations and cutscenes now release the triggers, pause the haptics and hold the light bar. The game's own pause, menus and inventory are still not detected: `IsGamePaused` takes a world context object, so it is not a parameterless getter, and no pawn-reachable menu flag was found.* **Menus, conversations and cutscenes never release the triggers.** `state.lua` has a `paused` hold and design guide section 4b requires it, but nothing sets `snap.paused`. | `poller.lua` reads `paused` from the snapshot; `main.lua` and `game.lua` never write it; 2.4 above | Read the pause and conversation signals and set `snap.paused`. Read: `UGameplayStatics::IsGamePaused` (Engine; not yet in `names.lua`, the header must be checked), `UFPVAnimInstance.bIsInConversation` (H: 22208), `AIndianaPlayerCharacter` cinematic flag if one exists (only `OnCinematicModeChange` is in the header, a delegate). Send: the existing release on pause (no new protocol lines). | Low to medium. The conversation bool lives on the first-person anim instance, which is destroyed on level change, so it needs the settle guard. Whether the pause signal covers inventory and the map is unknown. |
| 2 | **The game's own off switches are ignored** (adaptive triggers, light bar, rumble). Menu entries `EnableAdaptiveTriggers` and `EnableLightbar` are shown on PC. | 5.1 to 5.3; design guide O6; nothing in `lua/` reads the settings | Poll `UIndianaGameUserSettings` (found by class, H: 25134; D: instance in Transient) getters `GetControllerAdaptiveTriggersEnabled`, `GetControllerLightBarEnabled`, `GetControllerRumbleEnabled`, add them to the callable list in `names.lua`, treat off as off for triggers and light bar (reset both), and report rumble off to the DLL if the proxy does not already see it as silence. | Low. Three zero-parameter bool getters on one long-lived object. The settings session's design should land first. |
| 3 | *Closed (T33, `docs/lua-mod.md` "Rechamber"): the fire trigger is released while a weapon with a cycle of 0.75 s or more rechambers (23 of the 41 classes, including the tactical rifle); the 0.5 s pumps and 0.066 s Versatile pistols are left alone because the 250 ms poll cannot follow them. A DLL-side hold would cover all 41.* **Rechamber** after every shot on 41 classes (including the tactical rifle seen in play) is not read, so the trigger profile is armed while the weapon cannot fire. | 1.3; `UWeapon.IsRechambering()` (H: 39748); `bRequiresReChamberOnFire` | Add `IsRechambering` to the callable list; hold the right trigger off (or lighten it) while true and restore on false, as for reload. Confirm in play that the held state does not flutter at the 250 ms poll rate: a rechamber is shorter than most polls for fast weapons, so measure first. | Low (a getter). Medium for feel: a short hold at a slow poll may be invisible or may add lag. |
| 4 | *Left (T33): needs a protocol line. `GetBuildUpRatio` is the overheat meter, not the charge level; the charge level is `UFireMode.GetChargeProgress()` (H: 22527), but the DLL already ramps by time from the press using the sent charge time, and a live level needs a new `triggerfeel` field. See `docs/lua-mod.md`, "Charge ramp".* **Charge weapons feel the same all the way up.** 27 `Charge` and 7 `BurstCharge` classes (the standard marksman rifles, goo pistols, snipers, shrink ray, big bang) get a static `Charge` profile; the game exposes the charge level. | 1.2; `UWeapon.GetBuildUpRatio()` (H: 39772), `UWeaponMode.IsCharging()` (H: 40204), `UFireMode.ChargeLevels` | Poll the build-up ratio while the right trigger is held; send a rising trigger effect that follows it, and a cue at `ChargeMax`. Needs a protocol line the DLL accepts for a changing slope (check `command.h`). | Medium. Poll rate (250 ms) is slow for a ramp; may need a faster poll only while charging. |
| 5 | **Secondary modes and melee blocking.** 18 weapons have a `SecondaryMode` (both LMG families, the minigun, Armageddon's charge, Thunderstruck); melee has block, perfect block, power attack and sweep; every `AlternativeFireProfile` in the game's data is `None`, so the left trigger is never driven. | 1.3, 2.3; `UBlockComponent.bBlocking` (H: 16883), `EWeaponState::Blocking`, `UWeaponMode.IsCharging` | (a) Built (T33, flag `block_feel`, off by default; `docs/lua-mod.md` "Blocking"); (b) left. Two tickets. (a) Read `bBlocking` on the player's block component and give the left trigger resistance while blocking. (b) Play-test what the secondary mode does for the LMGs and minigun, then decide. | Medium. `BlockComponent` is reached through a pawn child; `bBlocking` is a plain bool, but its meaning for a ranged "block" is unknown. |
| 6 | **Throwables and gadget use.** Throwing holsters the weapon, so triggers release; nothing else happens. | 2.2; `EquippedThrowable` (H: 21943), `UThrowableAnimInstance.bThrowLoopAnimationRequested` (H: 38626), `UThrowable.bCookable` | Read the throw state, give the throw trigger a short break and a cook-hold resistance for cookable throwables. Optionally key the effect to `ThrowableType` or the damage type. | Medium. Throwing is a weapon-slot swap; the first throw in play will show which signal is stable. |
| 7 | *Beam half closed (T33, `docs/trigger-feel.md` "Beam weapons"): the spin beams and slow beams are sent as a continuous buzz (flag `beam_continuous`, default on, inside `trigger_feel`). The minigun is not touched.* **Minigun and beam weapons.** The minigun has a spin-up state, a custom profile and a secondary mode; the beam weapons are mapped as automatic fire. | 1.3; `EWeaponState::SpinningUp/SpinningDown/BeamLocked` (H: Arkansas_enums.hpp 7321 block) | Play-test the minigun and spin beam first; then decide whether a continuous-fire effect is needed. | Low for the test; unknown for the change. |

### Haptics and rumble

| # | Gap | Evidence | Proposed ticket | Risk |
|---|---|---|---|---|
| 8 | **Which events the game rumbles for is unknown beyond weapons.** The assets cover fire, charge, melee swing and melee hit only; damage taken, dodge, landing, gadgets, med kit and explosions have none. | Section 4 | A probe, not a feature: log every rumble request the proxy receives with a timestamp, together with a marker the Lua mod writes for each event it can poll (damage via health drop, dodge, landing via `bMovementStateIsInAir`, gadget active). One play session then shows which events already rumble and which are silent, and the missing ones become haptic events of our own (short pulses authored like the 0.2 s effects above). | Low. Read-only logging. |
| 9 | **Landing and damage taken** have no signal we can poll cleanly. | 2.3, 3.1; `OnJumpLanded`, `OnPlayerTakeDamage` are delegates | Decide with the IC whether to allow one narrow `RegisterHook` on each (never used in this mod; `docs/lua-mod.md` records why it was avoided). Without hooks, infer: a normalised-health drop between polls for damage, `bMovementStateIsInAir` falling edge for landing. | High with hooks (a game-thread hook was the class of failure that crashed run 4); low to medium for the inference, with lag up to 250 ms. |

### Light bar

| # | Gap | Evidence | Proposed ticket | Risk |
|---|---|---|---|---|
| 10 | **Damage flash in the type's colour** (seven colours already loaded, unused). | 3.1; delegate only | Infer the type: the health drop between polls gives the moment; the type needs a signal. Weapons the player *takes* damage from are not exposed; either use the last hit instigator's weapon type (`GetLastHitInstigator`, then its damage type) or hook `OnPlayerTakeDamage`. Send `lightbar solid r g b` for a short time and restore. | Medium to high (see gap 9). |
| 11 | *Closed in part (T33, `docs/lua-mod.md` "Poisoning and the med kit"): poisoning from `GetNormalizedRadToxicity` and the med kit from a rise in `GetCurrentToxicity`, both polled, flash-rate limited to 0.67 s, not yet played. Stack counts take a class argument and are not used; proximity left.* **Zyranium poisoning, proximity and med kit** have colours and effects in the game's data and no reader. | 2.2, 3.2; `GetNormalizedRadToxicity` (H: 24348), `UMedKitComponent.GetCurrentToxicity` (H: 28912), `GetStatusEffectStackCount` (H: 37357 block) | Poll rad toxicity and the two `SE_ZyraniumPosioning_*` stack counts to drive `ZyraniumPoisoning` through the existing `lightbar_enter/leave` events (no new protocol); use a toxicity jump to show `MedKit` briefly. Proximity needs the hazard hook, so leave it. | Low to medium. It is unverified that rad toxicity is the same quantity as zyranium poisoning. |
| 12 | **Low health, shield break, downed** have no data-driven state. | 3.2; `GetNormalizedHealth`, `GetNormalizedShieldHealth` (H: 24349, 24347) | Our own design (design guide 4c); poll the two normalised values, add a pulse below a threshold and a flash when the shield reaches zero. | Low. Only reads; the design needs the IC. |
| 13 | **Gadgets without a state** (dematerializer, multi-jump, rift device) and the **TTD meter**. | 2.1; `IsGadgetActivated`, `UTacticalTimeDilationComponent.GetMeter()` | Optional: a colour for the dematerializer from `IsGadgetActivated` plus the equipped gadget's class chain, and a meter-low state for time dilation. | Low. |

### Speaker candidates

| # | Gap | Evidence | Proposed ticket | Risk |
|---|---|---|---|---|
| 14 | **Radio, comms, audio logs.** The game has `URadioManager`, `UBroadcastManager`, `UAkRadioController` and `UAudioLogManager` (H: 16074) with `IsPlayingAudioLog()` and `CurrentAudioLogPlayState` (poll). Radio and broadcast classes expose no playing-state getter in the header (only station getters). | design guide 4d; D: the three managers exist in the gameplay dump | Research ticket: which Wwise events carry radio, comms and audio logs, and whether the existing in-process Wwise tap (`docs/architecture.md`) can isolate them by bus or event name. Then a gated copy of those events only, band-limited, with the audio-log poll as the start and stop signal. | Medium. Needs the Wwise event names, which this survey did not extract. |
| 15 | **Pickups, scanner pings, level up, quest update.** | 3.2; all events | Not worth a ticket until 8 and 14 are done; the signals are delegates. | n/a |

### Stats-driven trigger feel (follow-on)

The IC's direction is a formula from each weapon's own numbers. Section 1.7 and `weapon_stats.json` are its input: fire interval, burst count and timing, damage, magazine, reload, spread, recoil, charge, melee swing time and weight are all defined per weapon and vary widely (shot interval 0.07 to 3 s, magazine 1 to 333, damage 1 to 999). That work is ticket T32; it needs the family flags in 1.3 as test cases and a play session per family, since only three weapons have ever been felt.

### The ten that matter most (in this order)

1. Gap 1: release the triggers in menus, conversations and cutscenes.
2. Gap 2: honour the game's adaptive-trigger, light-bar and rumble switches.
3. Gap 3: hold the fire trigger during a rechamber.
4. Gap 5a: left-trigger resistance while melee blocking.
5. Gap 4: charge ramp from the build-up ratio.
6. Gap 8: the rumble-event probe.
7. Gap 11: zyranium poisoning and med kit on the light bar by polling.
8. Gap 10 with gap 9: damage flash, after the IC decides on a hook.
9. Gap 6: throwables.
10. Gap 14: radio and audio-log speaker research.

## 7. What could not be determined, and what only a play session can confirm

**Could not determine from the sources**
- The native default of `UFireMode.FireMode` (see 1.1): 57 weapons write no value. Almost certainly `Automatic`.
- What `StandardAmmoPool.PoolSize` means (a magazine or a pool). Reload times are in the same object but were not analysed.
- Expansion weapons: none exist as far as the files show. A pattern search of the whole mounted game (463,889 files, all four containers) for a `Weapon_*` asset under any path with `ARX` in it found nothing; `*/Weapon_*` found 366 assets, the same weapon blueprints as the listing plus a few audio and material assets. Whether `ARX1_Content` (319 listed files, none a weapon) is an expansion is a guess from its name.
- The string text for weapon names. Only the string ids were read; resolving them needs the string tables, which were not extracted. So the names `Minigun_Unique_Base` and the family names come from blueprint names, not from what the game shows the player.
- Whether `EquippedWeapon` is set while unarmed or while a gadget weapon is in use.
- Whether the settings entries `EnableAdaptiveTriggers` and `EnableLightbar` are actually visible to a PC player (the list has no platform condition; `DynamicOverrides` was not decoded beyond one key).
- The `SecondaryMode` semantics for the LMGs, the minigun and Armageddon (alt fire, overcharge, or a state of the same input).
- Whether `GetNormalizedRadToxicity` tracks zyranium poisoning. Companion abilities, lock-picking and hacking minigames have no state class in the headers.
- Throwable class names beyond the ten grenade blueprints and two recipes; the throwables' own items were not extracted.

**Only a play session can confirm**
- That the 57 unwritten weapons log `trigger mode Automatic` and feel right.
- That the other 30 or so families' profiles feel right; only three weapons have been tried.
- The minigun custom entry, the spin beam, the charge weapons and the launchers.
- That the shield projector and N-ray light bar states appear (only time dilation is confirmed).
- That `bBlocking`, `IsRechambering`, `GetBuildUpRatio` and the settings getters read as the headers say.
- Which events the game rumbles for beyond fire, charge and melee (gap 8).
- Whether the game's own rumble toggle silences the proxy.
