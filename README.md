# Mod Riding Skill Scaling

Author: gitcloud
Target Core: AzerothCore (WotLK 3.3.5a)
Database Changes: None (100% pure C++ in-memory module, zero SQL files)

A pure C++ module for AzerothCore (WotLK 3.3.5a) that scales ground and flying mount speeds by your trained Riding Skill tier and unlocks Apprentice Riding at Level 10 and Journeyman Riding at Level 20 in memory without permanent database changes.

## Features

- Dynamic Mount Speed Scaling: Ground and flying mounts automatically scale to your trained Riding Skill tier (Untrained, Apprentice 75, Journeyman 150, Expert 225, Artisan 300), regardless of the mount's base item speed.
- Early Riding Unlocks (Level 10 & Level 20):
  - Updates Riding Trainers in-game to offer Apprentice Riding at Level 10 and Journeyman Riding at Level 20.
  - Sends a green chat alert when reaching Level 10 and Level 20.
  - Lowers mount item required levels in memory at startup (Level 20 -> 10 for Apprentice mounts, Level 40 -> 20 for Journeyman mounts) without modifying your database.
- Configurable Speed Multipliers (Midnight Retail Defaults):
  - Untrained: 1.00x (+0%)
  - Apprentice Ground (Skill 75 / Level 10): 1.60x (+60%)
  - Journeyman Ground (Skill 150 / Level 20): 2.00x (+100%)
  - Expert Flying (Skill 225): 3.20x (+220%)
  - Artisan Flying (Skill 300): 5.20x (+420%)
- Zero SQL / Zero Permanent Changes: Disabling the module in .conf or removing it immediately restores Blizzlike behavior on server restart.

## Installation

1. Clone into your AzerothCore modules directory:
   cd /path/to/azerothcore-folder/modules
   git clone https://github.com/gitcloud/mod-riding-skill-scaling.git

2. Recompile and install from your build directory:
   cd /path/to/azerothcore-folder/build
   Run  cmake
   make -j$(nproc)
   make install

3. Copy the config template in etc/modules/:
   cd /path/to/azerothcore-folder/env/dist/etc/modules
   cp mod_riding_skill_scaling.conf.dist mod_riding_skill_scaling.conf

4. 4. Restart `worldserver` so the startup mount level adjustments take effect.
   - **Note:** If mount vendors still show old level requirements in-game, 
   close your WoW client and delete its `Cache` folder to clear cached tooltips.
 

## Configuration (etc/modules/mod_riding_skill_scaling.conf)

- ModRidingSkillScaling.Enable = 1 (1 = Enabled, 0 = Disabled)
- ModRidingSkillScaling.GMsOnly = 0 (0 = All players, 1 = GMs only)
- ModRidingSkillScaling.Debug = 0 (1 = Print applied speeds in chat, 0 = Off)
- ModRidingSkillScaling.ScaleGroundMounts = 1 (Scale ground mount speed)
- ModRidingSkillScaling.ScaleFlyingMounts = 1 (Scale flying mount air speed)
- ModRidingSkillScaling.FlyingMountGroundSpeed = 1 (Apply ground scaling when walking on a flying mount)
- ModRidingSkillScaling.Level10Unlock = 1 (Unlock Apprentice at Level 10, Journeyman at Level 20, and lower mount item levels)
- ModRidingSkillScaling.Speed.Untrained = 1.00
- ModRidingSkillScaling.Speed.Ground.Apprentice = 1.60
- ModRidingSkillScaling.Speed.Ground.Journeyman = 2.00
- ModRidingSkillScaling.Speed.Fly.Expert = 3.20
- ModRidingSkillScaling.Speed.Fly.Artisan = 5.20

Use `.reload config` in-game to apply speed multiplier or toggle changes without restarting.

## License

Released under the MIT License.
