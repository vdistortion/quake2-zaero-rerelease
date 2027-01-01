#include "header/local.h"
#undef Q2_DLL_EXPORTED
#define Q2_DLL_EXPORTED
#define GetGameAPI ZaeroAPI
#include "g_main.c"

// Keep Yamagi's field tables and function-name serialization, but route the
// stream to Enhanced's in-memory save callbacks.
extern size_t Z_Read(void *, size_t, size_t, FILE *);
extern size_t Z_Write(const void *, size_t, size_t, FILE *);
#define fopen(path, mode) ((FILE *)&globals)
#define fclose(file) ((void)0)
#define fread Z_Read
#define fwrite Z_Write
#include "savegame/savegame.c"
