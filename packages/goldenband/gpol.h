// gpol.h — trained policies that are networks: `.gpolicy` format v2 (format/GROBOT_FORMAT.md).
// v1 files (one linear layer, grl.h) are what gbtrain writes for bolted-down arms; v2 is what
// tools/gbdog writes: three dense layers, float32, run by PARENA stdlib/goldenband/policy.prn.
// The header carries the hashes of the robot and the reward it was trained against, like v1.
#ifndef GOLDENBAND_GPOL_H
#define GOLDENBAND_GPOL_H

#include <stdint.h>

#define GPOL_MAX_LAYER 256
#define GPOL_MAX_FLOATS 65536

typedef struct {
    int eyes, a, b, out;              // layer widths: what it sees, two hidden, what it answers
    unsigned char robot_hash[32];     // sha256 of the .grobot.json it was trained on
    unsigned char reward_id[32];      // sha256 of robot, clips and reward profile
    unsigned char weights_hash[32];   // sha256 of the weights as stored
    float weights[GPOL_MAX_FLOATS];
} GPolNet;

int gpol_floats(int eyes, int a, int b, int out);
// Loads and checks a file (sizes, hash of the weights). Returns 1 on success. No heap.
int gpol_load(const char *path, GPolNet *net);
int gpol_save(const char *path, GPolNet *net); // fills weights_hash
// x holds what it sees in x[0..eyes) and must have room for eyes + a + b + out floats; the answer is
// copied to out.
void gpol_run(const GPolNet *net, float *x, float *out);

#endif // GOLDENBAND_GPOL_H
