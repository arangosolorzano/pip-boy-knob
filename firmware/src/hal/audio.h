#pragma once

// Sound tests: output through the PCM5100A DAC (jack) and the board's PDM microphone. They run in their own
// task (core 0) and only open the hardware while they last.
enum class AudioState { Idle, Beeping, Recording, Playing, Failed };

bool audio_begin();
void audio_test_beeps();  // two beeps
void audio_test_mic();    // records 3 s and plays them back
AudioState audio_state();
