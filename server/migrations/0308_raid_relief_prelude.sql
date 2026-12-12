-- Titan 23 / Horloger 6: the relief group takes everything over as it was left (docs/RAIDS.md « Le groupe de relève
-- reprend tout tel quel », docs/HORLOGER.md §22).
--
-- raid_instances.prelude: a relief instance's first own step. Its relay (coop.ts) starts from the wiped instance's game
-- (that relay's own storage, never a game's word): every computer of the relief replays those steps, then goes on from
-- them at this step, the zones exactly as the wiped group left them. NULL or 0: nothing was imported (a fresh instance,
-- as before). The reports of the relief count from this step on (raidZones.ts: its pace, nothing before it); a world's
-- guardian keeps one part per chain of instances (the wiped one and its reliefs: raidHorloger.ts damageKeyOf).
ALTER TABLE raid_instances ADD COLUMN prelude INTEGER;
