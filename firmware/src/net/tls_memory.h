#pragma once

// Encrypted connections do not fit in internal memory; in PSRAM they do. Call it before opening one.
void tls_memory_in_psram();
