# Credits and disclosures

Developer: Ervin Ashley

## Engine and libraries

- Emerald engine, commit `0c7530b40cc4f6746c82bdea2abffc31b7125c70` (MIT)
- Third-party libraries: see THIRD_PARTY_LICENSES.txt
- nlohmann/json 3.12.0 (MIT), already fetched by Emerald; used only in game data loaders

## AI tools

- Grok Bot: prepared the generic build, packaging and continuous integration setup.
- Code for M0, M1, M2, the effects pass, the protagonist sprite pass, the infantry sprite pass and the shieldbearer sprite pass was written by AI coding agents (Grok Bot / Grok Build cloud agents) under Ervin's direction.

## Assets and other reused material

- Placeholder unit, corpse, projectile, HUD and effects shapes are generated at runtime. No paid or commercial art is included.
- Dot is ChatGPT ("Sol"), Ervin's AI lead designer. ImageGen means ChatGPT image generation.
- Protagonist idle, walk and cast atlases (`assets/sprites/necromancer_idle.png`, `necromancer_walk.png`, `necromancer_cast.png`) were created by Dot, ChatGPT ("Sol"), with ChatGPT image generation after the jam began, from the Game Director-approved reference. Technical cell packing, palette reduction, stable-head/torso walk-frame compositing, and limited limb and boot pixel corrections were done with ImageMagick. No spells or effects are baked in. No third-party game assets used.
- Crown Infantry and Undead Infantry idle sheets (`assets/sprites/crown_infantry_idle.png`, `undead_infantry_idle.png`) were created by Dot, ChatGPT ("Sol"), with ChatGPT image generation after the jam began, referencing the approved necromancer idle art for style. Technical packing, palette restriction, alpha threshold and production-cell splitting used ImageMagick. The targeted Crown tabard recolor and Undead eye glints were added by Dot with ImageMagick at native pixel resolution. No third-party game assets used.
- Crown Infantry and Undead Infantry walk atlases (`assets/sprites/crown_infantry_walk.png`, `undead_infantry_walk.png`) were assembled by Dot, ChatGPT ("Sol"), from the approved idle pixel clusters and a ChatGPT image generation four-pose walk concept. Native-resolution packing and pixel-cluster transforms used ImageMagick. No third-party game assets used.
- Crown Infantry and Undead Infantry melee atlases (`assets/sprites/crown_infantry_attack.png`, `undead_infantry_attack.png`) were made by Dot, ChatGPT ("Sol"), from the approved idle art and ChatGPT image generation three-pose melee references. Native packing used the approved pixel clusters, ImageMagick, and deterministic arm and blade cluster assembly. No third-party game assets used. Both atlases were approved by Ervin on 2027-01-01.
- Crown Archer and Undead Archer idle sheets (`assets/sprites/crown_archer_idle.png`, `undead_archer_idle.png`) were made by Dot, ChatGPT ("Sol"), from a ChatGPT image generation archer concept using the approved infantry art as style reference. Native crop, nearest-neighbor resampling, family palette restriction, one-pixel neck compression, alpha, and anchor packing used ImageMagick and technical pixel cluster assembly. No third-party game assets used. Approved by Ervin on 2027-01-01.
- Crown Archer and Undead Archer walk atlases (`assets/sprites/crown_archer_walk.png`, `undead_archer_walk.png`) were made by Dot, ChatGPT ("Sol"), from a ChatGPT image generation walk pose reference based on the approved archer idles. Native packing and pixel-cluster assembly reused the approved upper-body and gear pixels, with concept-derived leg placements and a one-pixel bow-hand shift. No third-party game assets used. Approved by Ervin on 2027-01-01.
- Crown Infantry death and corpse, Undead Infantry death, and Undead Infantry raise sheets (`assets/sprites/crown_infantry_death.png`, `undead_infantry_death.png`, `undead_infantry_raise.png`) were made by Dot, ChatGPT ("Sol"), from a ChatGPT image generation lifecycle concept using the approved infantry art as reference. Native packing, family palette mapping, tabard and eye-glint correction, and fixed ground alignment used ImageMagick. No third-party game assets used. Approved by Ervin on 2027-01-01.
- Crown Shieldbearer and Undead Shieldbearer idle sheets (`assets/sprites/crown_shieldbearer_idle.png`, `undead_shieldbearer_idle.png`) are an original AI-generated concept by Dot (ChatGPT "Sol", the AI lead designer), pixel-corrected with Node.js and ImageMagick. No third-party assets.
- Crown Shieldbearer and Undead Shieldbearer walk atlases (`assets/sprites/crown_shieldbearer_walk.png`, `undead_shieldbearer_walk.png`) were assembled by Dot from the approved shieldbearer idle pixel clusters with Node.js and ImageMagick. No new third-party assets.
- Crown Shieldbearer and Undead Shieldbearer melee atlases (`assets/sprites/crown_shieldbearer_attack.png`, `undead_shieldbearer_attack.png`) were assembled by Dot from the approved shieldbearer idle and walk pixel clusters. No new third-party assets.
- Crown Shieldbearer death and corpse, Undead Shieldbearer death, and Undead Shieldbearer raise sheets (`assets/sprites/crown_shieldbearer_death.png`, `undead_shieldbearer_death.png`, `undead_shieldbearer_raise.png`) were made by Dot from a lifecycle concept using the approved shieldbearer and infantry art as reference. Native packing and ground alignment used Node.js and ImageMagick. No third-party assets. The revised Undead Shieldbearer raise moves the kneel 6 px right without redrawing it. Approved by Ervin via the Game Art Director on 2027-01-01.
- Crown Archer death and corpse, Undead Archer death, and Undead Archer raise sheets (`assets/sprites/crown_archer_death.png`, `undead_archer_death.png`, `undead_archer_raise.png`) were made by Dot, ChatGPT ("Sol"), from an original ImageGen archer lifecycle concept using the approved archer sprites and shieldbearer lifecycle poses as reference. Cropping, palette-restricted native pixel mapping, hand/eye/boot refinements, corpse footprint matching and QA used Node.js and ImageMagick. No third-party assets. Approved by Ervin via the Game Art Director on 2027-01-01.
- No CC0 asset packs are used in M1, M2, the effects pass, the protagonist sprite pass, the infantry sprite pass or the shieldbearer sprite pass.
