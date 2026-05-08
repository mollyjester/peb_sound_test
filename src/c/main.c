/*
 * peb_sound_test / main.c
 *
 * A Pebble watch app that plays sounds via the Speaker API.
 *
 * UP   button  – plays a random single tone (note C4–E5, 1–3 s).
 * DOWN button  – plays a random polyphonic melody chosen from:
 *                  0) Die With A Smile  (Lady Gaga & Bruno Mars) – Chorus 1
 *                  1) Eye of the Tiger  (Survivor)               – first 10 s
 *                  2) Welcome to the Jungle (Guns N' Roses)      – first 10 s
 *
 * The watch screen is updated to reflect what is currently playing.
 * Platforms without a speaker (aplite, basalt, chalk, diorite) compile
 * cleanly; the speaker_* calls are no-ops on those platforms.
 */

#include <pebble.h>

/* ------------------------------------------------------------------ */
/*  UI globals                                                          */
/* ------------------------------------------------------------------ */

static Window    *s_window;
static TextLayer *s_title_layer;
static TextLayer *s_status_layer;
static TextLayer *s_hint_layer;
static char       s_status_buf[64];

/* ------------------------------------------------------------------ */
/*  Random-tone table  (frequency Hz, display name)                    */
/* ------------------------------------------------------------------ */

static const struct {
    uint16_t    freq_hz;
    const char *name;
} s_tones[] = {
    { 262, "C4" }, { 294, "D4" }, { 330, "E4" }, { 349, "F4" },
    { 392, "G4" }, { 440, "A4" }, { 494, "B4" }, { 523, "C5" },
    { 587, "D5" }, { 659, "E5" },
};

#define NUM_TONES ((int)(sizeof(s_tones) / sizeof(s_tones[0])))

/* ================================================================== */
/*  Melody data                                                         */
/* ================================================================== */

/*
 * SpeakerNote fields (in order, struct is PACKED):
 *   uint8_t  midi_note    – MIDI pitch (0=rest, 60=C4)
 *   uint8_t  waveform     – SpeakerWaveform
 *   uint16_t duration_ms  – note duration (max 10 000 ms)
 *   uint8_t  velocity     – 0-127 (0 = use global volume)
 *   uint8_t  reserved     – must be 0
 */

/* ------------------------------------------------------------------ */
/*  Melody 1: Die With A Smile (Lady Gaga & Bruno Mars) – Chorus 1    */
/*  Key: A minor   Chords: Am – C – F – G                             */
/* ------------------------------------------------------------------ */

static const SpeakerNote s_dws_melody[] __attribute__((unused)) = {
    /* Am phrase: rising to E4 then descending */
    { 64, SpeakerWaveformSine, 300, 100, 0 }, /* E4 */
    { 64, SpeakerWaveformSine, 300, 100, 0 }, /* E4 */
    { 62, SpeakerWaveformSine, 200, 100, 0 }, /* D4 */
    { 60, SpeakerWaveformSine, 300, 100, 0 }, /* C4 */
    { 59, SpeakerWaveformSine, 200, 100, 0 }, /* B3 */
    /* C phrase: A3 resolve, then climbing back */
    { 57, SpeakerWaveformSine, 600, 100, 0 }, /* A3 */
    { 60, SpeakerWaveformSine, 200, 100, 0 }, /* C4 */
    { 62, SpeakerWaveformSine, 200, 100, 0 }, /* D4 */
    { 64, SpeakerWaveformSine, 400, 100, 0 }, /* E4 */
    {  0, SpeakerWaveformSine, 100,   0, 0 }, /* rest */
    /* F phrase: descending from F4 */
    { 65, SpeakerWaveformSine, 300, 100, 0 }, /* F4 */
    { 64, SpeakerWaveformSine, 200, 100, 0 }, /* E4 */
    { 62, SpeakerWaveformSine, 200, 100, 0 }, /* D4 */
    { 60, SpeakerWaveformSine, 300, 100, 0 }, /* C4 */
    /* G phrase: cadence down to G3 */
    { 59, SpeakerWaveformSine, 200, 100, 0 }, /* B3 */
    { 57, SpeakerWaveformSine, 200, 100, 0 }, /* A3 */
    { 55, SpeakerWaveformSine, 800, 100, 0 }, /* G3 */
    {  0, SpeakerWaveformSine, 200,   0, 0 }, /* rest */
};

static const SpeakerNote s_dws_bass[] __attribute__((unused)) = {
    { 45, SpeakerWaveformSquare, 1300, 55, 0 }, /* A2 – Am */
    { 48, SpeakerWaveformSquare, 1200, 55, 0 }, /* C3 – C  */
    { 41, SpeakerWaveformSquare, 1200, 55, 0 }, /* F2 – F  */
    { 43, SpeakerWaveformSquare, 1300, 55, 0 }, /* G2 – G  */
    { 45, SpeakerWaveformSquare,  700, 55, 0 }, /* A2 – Am */
};

/* ------------------------------------------------------------------ */
/*  Melody 2: Eye of the Tiger (Survivor) – first ~10 s               */
/*  Key: C minor  Main guitar riff                                     */
/* ------------------------------------------------------------------ */

static const SpeakerNote s_eott_melody[] __attribute__((unused)) = {
    /* Phrase A – short G3 hits then falling interval */
    { 55, SpeakerWaveformSawtooth, 150, 110, 0 }, /* G3 */
    {  0, SpeakerWaveformSine,      80,   0, 0 }, /* rest */
    { 55, SpeakerWaveformSawtooth, 150, 110, 0 }, /* G3 */
    {  0, SpeakerWaveformSine,      80,   0, 0 }, /* rest */
    { 58, SpeakerWaveformSawtooth, 350, 110, 0 }, /* Bb3 */
    { 56, SpeakerWaveformSawtooth, 350, 110, 0 }, /* Ab3 */
    { 55, SpeakerWaveformSawtooth, 500, 110, 0 }, /* G3 */
    {  0, SpeakerWaveformSine,     200,   0, 0 }, /* rest */
    /* Phrase B – same start, ascending finish */
    { 55, SpeakerWaveformSawtooth, 150, 110, 0 }, /* G3 */
    {  0, SpeakerWaveformSine,      80,   0, 0 }, /* rest */
    { 55, SpeakerWaveformSawtooth, 150, 110, 0 }, /* G3 */
    {  0, SpeakerWaveformSine,      80,   0, 0 }, /* rest */
    { 58, SpeakerWaveformSawtooth, 250, 110, 0 }, /* Bb3 */
    { 60, SpeakerWaveformSawtooth, 250, 110, 0 }, /* C4  */
    { 62, SpeakerWaveformSawtooth, 700, 110, 0 }, /* D4  */
    {  0, SpeakerWaveformSine,     100,   0, 0 }, /* rest */
    /* Phrase C – ascending run from Eb3 to G3 */
    { 51, SpeakerWaveformSawtooth, 350, 110, 0 }, /* Eb3 */
    { 53, SpeakerWaveformSawtooth, 350, 110, 0 }, /* F3  */
    { 55, SpeakerWaveformSawtooth, 800, 110, 0 }, /* G3  */
};

static const SpeakerNote s_eott_bass[] __attribute__((unused)) = {
    { 43, SpeakerWaveformSquare,  600, 60, 0 }, /* G2 */
    { 43, SpeakerWaveformSquare,  600, 60, 0 }, /* G2 */
    { 43, SpeakerWaveformSquare,  600, 60, 0 }, /* G2 */
    { 36, SpeakerWaveformSquare,  600, 60, 0 }, /* C2 */
    { 43, SpeakerWaveformSquare,  600, 60, 0 }, /* G2 */
    { 43, SpeakerWaveformSquare, 1200, 60, 0 }, /* G2 */
    { 38, SpeakerWaveformSquare,  600, 60, 0 }, /* D2 */
    { 43, SpeakerWaveformSquare, 1200, 60, 0 }, /* G2 */
};

/* ------------------------------------------------------------------ */
/*  Melody 3: Welcome to the Jungle (GN'R) – first ~10 s              */
/*  Key: A  Pentatonic riff                                            */
/* ------------------------------------------------------------------ */

static const SpeakerNote s_wttj_melody[] __attribute__((unused)) = {
    /* Sliding intro: rapid ascending notes */
    { 45, SpeakerWaveformSawtooth,  80, 100, 0 }, /* A2 */
    { 52, SpeakerWaveformSawtooth,  80, 100, 0 }, /* E3 */
    { 57, SpeakerWaveformSawtooth,  80, 100, 0 }, /* A3 */
    { 64, SpeakerWaveformSawtooth, 250, 110, 0 }, /* E4 */
    {  0, SpeakerWaveformSine,     200,   0, 0 }, /* rest */
    /* Main riff bar 1 */
    { 69, SpeakerWaveformSawtooth, 200, 110, 0 }, /* A4 */
    {  0, SpeakerWaveformSine,      50,   0, 0 }, /* rest */
    { 69, SpeakerWaveformSawtooth, 150, 110, 0 }, /* A4 */
    {  0, SpeakerWaveformSine,      50,   0, 0 }, /* rest */
    { 69, SpeakerWaveformSawtooth, 300, 110, 0 }, /* A4 */
    { 67, SpeakerWaveformSawtooth, 200, 110, 0 }, /* G4 */
    { 69, SpeakerWaveformSawtooth, 400, 110, 0 }, /* A4 */
    {  0, SpeakerWaveformSine,     100,   0, 0 }, /* rest */
    /* Main riff bar 2 */
    { 67, SpeakerWaveformSawtooth, 200, 110, 0 }, /* G4 */
    { 69, SpeakerWaveformSawtooth, 200, 110, 0 }, /* A4 */
    { 64, SpeakerWaveformSawtooth, 300, 110, 0 }, /* E4 */
    { 62, SpeakerWaveformSawtooth, 200, 110, 0 }, /* D4 */
    { 57, SpeakerWaveformSawtooth, 600, 100, 0 }, /* A3 */
    /* Connecting phrase */
    { 55, SpeakerWaveformSawtooth, 200, 100, 0 }, /* G3 */
    { 57, SpeakerWaveformSawtooth, 200, 100, 0 }, /* A3 */
    { 60, SpeakerWaveformSawtooth, 300, 100, 0 }, /* C4 */
    { 59, SpeakerWaveformSawtooth, 200, 100, 0 }, /* B3 */
    { 57, SpeakerWaveformSawtooth, 600, 100, 0 }, /* A3 */
};

static const SpeakerNote s_wttj_bass[] __attribute__((unused)) = {
    { 33, SpeakerWaveformSquare,  700, 60, 0 }, /* A1 */
    { 33, SpeakerWaveformSquare,  700, 60, 0 }, /* A1 */
    { 33, SpeakerWaveformSquare,  700, 60, 0 }, /* A1 */
    { 33, SpeakerWaveformSquare,  700, 60, 0 }, /* A1 */
    { 38, SpeakerWaveformSquare,  700, 60, 0 }, /* D2 */
    { 33, SpeakerWaveformSquare,  700, 60, 0 }, /* A1 */
    { 36, SpeakerWaveformSquare,  700, 60, 0 }, /* C2 */
    { 35, SpeakerWaveformSquare,  700, 60, 0 }, /* B1 */
    { 33, SpeakerWaveformSquare, 1400, 60, 0 }, /* A1 */
};

/* ================================================================== */
/*  Melody track table                                                  */
/* ================================================================== */

#define NUM_MELODIES 3

static const SpeakerTrack s_melody_tracks[NUM_MELODIES][2] __attribute__((unused)) = {
    { /* 0 – Die With A Smile */
        { s_dws_melody,  sizeof(s_dws_melody)  / sizeof(s_dws_melody[0]),  NULL },
        { s_dws_bass,    sizeof(s_dws_bass)    / sizeof(s_dws_bass[0]),    NULL },
    },
    { /* 1 – Eye of the Tiger */
        { s_eott_melody, sizeof(s_eott_melody) / sizeof(s_eott_melody[0]), NULL },
        { s_eott_bass,   sizeof(s_eott_bass)   / sizeof(s_eott_bass[0]),   NULL },
    },
    { /* 2 – Welcome to the Jungle */
        { s_wttj_melody, sizeof(s_wttj_melody) / sizeof(s_wttj_melody[0]), NULL },
        { s_wttj_bass,   sizeof(s_wttj_bass)   / sizeof(s_wttj_bass[0]),   NULL },
    },
};

static const char * const s_melody_names[NUM_MELODIES] __attribute__((unused)) = {
    "Die With A Smile",
    "Eye of the Tiger",
    "Welcm 2 Jungle",
};

/* ================================================================== */
/*  Speaker finish callback                                             */
/* ================================================================== */

static void __attribute__((unused)) speaker_finish_cb(SpeakerFinishReason reason, void *ctx) {
    (void)ctx;
    /* Reset display only on natural completion.
     * SpeakerFinishReasonStopped fires when speaker_stop() is called
     * by a new button press – we ignore it so the new status stays. */
    if (reason == SpeakerFinishReasonDone) {
        text_layer_set_text(s_status_layer, "Ready");
    }
}

/* ================================================================== */
/*  Button handlers                                                     */
/* ================================================================== */

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
    (void)recognizer;
    (void)context;

    int      idx    = rand() % NUM_TONES;
    int      dur_ms = 1000 + (rand() % 2001); /* 1 000 – 3 000 ms */

    snprintf(s_status_buf, sizeof(s_status_buf),
             "Note: %s\n%d ms", s_tones[idx].name, dur_ms);
    text_layer_set_text(s_status_layer, s_status_buf);

    (void)speaker_stop();
    (void)speaker_play_tone(s_tones[idx].freq_hz, (uint32_t)dur_ms,
                            100, SpeakerWaveformSine);
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
    (void)recognizer;
    (void)context;

    int mel = rand() % NUM_MELODIES;

    snprintf(s_status_buf, sizeof(s_status_buf),
             "Playing:\n%s", s_melody_names[mel]);
    text_layer_set_text(s_status_layer, s_status_buf);

    (void)speaker_stop();
    (void)speaker_play_tracks(s_melody_tracks[mel], 2, 100);
}

static void click_config_provider(void *context) {
    (void)context;
    window_single_click_subscribe(BUTTON_ID_UP,   up_click_handler);
    window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
}

/* ================================================================== */
/*  Window lifecycle                                                    */
/* ================================================================== */

static void window_load(Window *window) {
    (void)window;
    Layer  *root   = window_get_root_layer(s_window);
    GRect   bounds = layer_get_bounds(root);
    int16_t w      = bounds.size.w;
    int16_t h      = bounds.size.h;

    /* Title bar */
    s_title_layer = text_layer_create(GRect(0, 5, w, 20));
    text_layer_set_font(s_title_layer,
                        fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
    text_layer_set_text_alignment(s_title_layer, GTextAlignmentCenter);
    text_layer_set_text(s_title_layer, "PEB SOUND TEST");
    layer_add_child(root, text_layer_get_layer(s_title_layer));

    /* Status area (main information) */
    s_status_layer = text_layer_create(GRect(5, 30, w - 10, h - 60));
    text_layer_set_font(s_status_layer,
                        fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
    text_layer_set_text_alignment(s_status_layer, GTextAlignmentCenter);
    text_layer_set_overflow_mode(s_status_layer, GTextOverflowModeWordWrap);
    text_layer_set_text(s_status_layer, "Ready");
    layer_add_child(root, text_layer_get_layer(s_status_layer));

    /* Hint bar at bottom */
    s_hint_layer = text_layer_create(GRect(5, h - 28, w - 10, 23));
    text_layer_set_font(s_hint_layer,
                        fonts_get_system_font(FONT_KEY_GOTHIC_14));
    text_layer_set_text_alignment(s_hint_layer, GTextAlignmentCenter);
    text_layer_set_text(s_hint_layer, "UP=note  DOWN=melody");
    layer_add_child(root, text_layer_get_layer(s_hint_layer));
}

static void window_unload(Window *window) {
    (void)window;
    text_layer_destroy(s_title_layer);
    text_layer_destroy(s_status_layer);
    text_layer_destroy(s_hint_layer);
}

/* ================================================================== */
/*  App lifecycle                                                       */
/* ================================================================== */

static void init(void) {
    srand((unsigned int)time(NULL));

    s_window = window_create();
    window_set_click_config_provider(s_window, click_config_provider);
    window_set_window_handlers(s_window, (WindowHandlers){
        .load   = window_load,
        .unload = window_unload,
    });
    window_stack_push(s_window, true /* animated */);

    (void)speaker_set_finish_callback(speaker_finish_cb, NULL);
    (void)speaker_set_volume(100);
}

static void deinit(void) {
    (void)speaker_stop();
    window_destroy(s_window);
}

int main(void) {
    init();
    app_event_loop();
    deinit();
    return 0;
}
