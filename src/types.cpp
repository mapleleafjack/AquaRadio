#include "types.h"

/* ── Encoder / brightness / volume tuning ───────────────────── */
const float kVolStep = 0.02f;
const float kVolMin  = 0.00f;
const float kVolMax  = 1.00f;
const int   kBrStep  = 4;
const int   kDetent  = 4;

/* ── Radio-station list ─────────────────────────────────────── */
const char* kStationNames[] = {
    "PsyRadio Chill",
    "PsyRadio Progressive",
    "NPO Radio 1"
};

const char* kStationURLs[] = {
    "http://65.109.32.21:8020/stream",
    "http://65.109.32.21:8010/stream",
    "http://icecast.omroep.nl/radio1-bb-mp3"
};

const int kStationCount = sizeof(kStationURLs) / sizeof(kStationURLs[0]);
