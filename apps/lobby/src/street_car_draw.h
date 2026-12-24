/* street_car_draw.h -- the cars in BIG_O's streets, drawn like everything else there (ink_model.h). What each kind is shaped like and
 * what it is painted are PARENA (stdlib/shankpit/street_car_rules.prn); a car's paint is its own (bigo_cars_paint), whoever is in it. */
#ifndef SHANKPIT_STREET_CAR_DRAW_H
#define SHANKPIT_STREET_CAR_DRAW_H
#include "../../../packages/common/protocol.h"
/* inside draw_buggy_entity's transform: +z is the nose, +x the car's left, the road at y -2.2 */
void street_car_draw(const BuggyState *b, unsigned now_ms);
#endif
