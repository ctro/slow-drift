/* SPDX-License-Identifier: MPL-2.0 */
/* Drift on the FM-1: the app's half of the contract with fm1-base (from its template). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "SLOW DRIFT"
#define APP_TAGLINE "a small world that plays itself"
#define APP_SPLASH_RGB RGB(236, 200, 150)
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 48u)       /* the screen is drawn in five strips: the engine needs the memory */

enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_COUNT, OBJ_VOICE, OBJ_NOBJ };   /* saved worlds and knobs; the panel's own; power-ons */
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#ifdef PLAT_HOST
#define APP_HOST_EXPECT
#endif
int app_expect(const char *what, int *got);
