#pragma once
#include <stdint.h>

// Sound tests: output through the PCM5100A DAC (jack or speaker) and the board's PDM microphone. They run in their own
// task (core 0) and only open the hardware while they last.
enum class AudioState { Idle, Beeping, Recording, Playing, Failed, Finding };

bool audio_begin();
void audio_test_beeps();  // two beeps
void audio_test_mic();    // records 3 s and plays them back
void audio_find();        // beeps for 15 s, to find the knob
void audio_find_stop();
AudioState audio_state();

// Sound output for the radio and the AI. Only one user at a time: opening waits up to 2 s for the other to finish.
bool audio_out_open(int rate_hz);
void audio_out_write(const int16_t* stereo, int frames);  // blocks while the output buffer is full
void audio_out_close();

// The microphone as it comes: 16 kHz stereo with an offset (see MicTrack). Only one user at a time.
bool mic_open();  // takes 1/3 s; false if somebody else is using it or memory is short
int mic_read(int16_t* stereo, int frames, int timeout_ms);  // frames read; fewer if the time runs out
void mic_close();
