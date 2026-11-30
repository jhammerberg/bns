#ifndef SPELL_FX_H
#define SPELL_FX_H

#include <stdbool.h>
#include <stdint.h>

// Procedural pixels only: no rectangular sprite/background or particle allocations.
void spell_poison_draw(int from_y, int to_y, bool near_target, uint32_t age, uint32_t seed);
void spell_poison_mist(int hit_y, bool near_target, uint32_t now, uint32_t remaining_ms);
void spell_meteor_draw(int hit_y, bool near_target, uint32_t age, uint32_t seed);

#endif
