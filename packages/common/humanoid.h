/* humanoid.h -- how big a person is. One number, for everybody who has two legs and a face: THE BIG O, the dead, The Men, the scientists, and the
 * citizens, who are all pirates.
 *
 * Founder 2026-12-30: "can we make all of the character models a bit smaller? use phi divide everything with the characters (HUMANOIDS THE ZOMBIES AND
 * THE PIRATES AND THE PLAYER DO NOT ADJUST THE SIZE OF THE ROBOT DOGS OR ROBOT RAPTORS) also the player is like smooshed thru the floor", and then:
 * "do it double phi / 1.618 / 1.618".
 *
 * Why it was wrong: the bodies were modelled about 7 units tall, and your eyes are 2.59 over the ground (physics.h EYE_HEIGHT). So you saw the city
 * from everybody's hips, as if you stood in the floor to the waist. 7 / phi / phi is 2.67: now your eyes are where your eyes are.
 *
 * The models keep the units they were drawn in ("body units", a body about 7 tall): a hand at 4.3, a hip at 3.25. HU() turns a height like that into
 * the world's units. Whatever is not a person does not use this: robot dogs, raptors, sharks, THE DUCK and what hatches, BIG RIG, bugs, birds. */
#ifndef SHANKPIT_HUMANOID_H
#define SHANKPIT_HUMANOID_H

#define HUMANOID_PHI  1.618f
#define HUMANOID_SIZE (1.0f / (HUMANOID_PHI * HUMANOID_PHI))      /* 0.38197 */
#define HU(body_units) ((body_units) * HUMANOID_SIZE)

#define HUMANOID_TALL   2.90f            /* what a person needs over his head: 7 of theirs, the hat, and no eye in the ceiling (physics.h PLAYER_HEIGHT) */
#define HUMANOID_EYES   2.59f            /* everybody sees from where you do (EYE_HEIGHT) */
#define HUMANOID_CHEST  HU(4.6f)         /* where a beam, a bite or a bullet meant for him goes */
#define HUMANOID_LOW    HU(3.0f)         /* the same, of one who crouches */
#define HUMANOID_GUN    HU(4.6f)         /* the muzzle of a gun at his shoulder */
#define HUMANOID_GUN_LOW HU(3.0f)
#define HUMANOID_SEAT   (1.7f * (1.0f - HUMANOID_SIZE))      /* chairs did not shrink: whoever sits is this much higher than his own legs would have him */
#define HUMANOID_CRATE  1.45f            /* nor did counters: whoever serves behind one stands on a crate */
#define HUMANOID_MARK(body_units) (HU(body_units) + 0.6f)    /* a name, a bubble, a stone turning: over his head */
#endif
