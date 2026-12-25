#pragma once
#include <stdint.h>

// Sound tests: output through the PCM5100A DAC (jack or speaker) and the board's PDM microphone. They run in their own
// task (core 0) and only open the hardware while they last.
enum class AudioState { Idle, Beeping, Recording, Playing, Failed };

bool audio_begin();
void audio_test_beeps();  // two beeps
void audio_test_mic();    // records 3 s and plays them back
AudioState audio_state();

// Sound output for the radio. Only one user at a time: opening waits up to 2 s for the other to finish.
bool audio_out_open(int rate_hz);
void audio_out_write(const int16_t* stereo, int frames);  // blocks while the output buffer is full
void audio_out_close();
