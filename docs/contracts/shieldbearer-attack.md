# Shieldbearer melee attack contract (approved Jan 1, 2027)

Files: `crown_shieldbearer_attack.png`, `undead_shieldbearer_attack.png`
- 144x144, 48x48 cells, binary alpha. Rows S / E / N (W = mirror of E). Columns wind-up / strike / recovery.
- Foot anchor matches the shieldbearer idle/walk; boots planted, head unchanged (except where the Crown N strike blade passes in front of the helmet).
- Visual timings (reused from infantry, visual only, not balance):
  - Crown: wind-up 90 ms, strike 80 ms, recovery 120 ms (total 290 ms)
  - Undead: wind-up 260 ms, strike 140 ms, recovery 220 ms (total 620 ms)
- The attack interval (1.15 s proposed in the M2 brief) must be confirmed by Coder; both totals fit inside it.
- Undead cleanup: 5 pinholes filled with outline #1C0F0F (S wind-up (14,33),(14,38),(14,40); E recovery local (17,40),(18,43)). No other pixels changed.
- In-engine readability check at 1x (doesn't block integration): Undead E strike (the shield hides most of the arm, only the blade shows) and S strikes on both factions (the blade swings down to screen-left, not straight at the camera).
