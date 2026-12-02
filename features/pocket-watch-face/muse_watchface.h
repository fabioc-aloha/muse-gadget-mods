/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

/*
 * The pocket watch idle face (muse-gadget-mods feature 001): an analog
 * pocket watch drawn over the face after a stretch with no touch or
 * press, dismissed by the next one. Time comes from muse_clock (the
 * phone sets it); before the phone has synced there is nothing true
 * to show, so the face never appears. Auto-sleep is not touched: the
 * gadget's own sleep setting still applies over it.
 *
 * On the device the feature is CONFIG_MUSE_POCKET_WATCH; the
 * simulator and host tests build it, as they build the home.
 */

#include <stdbool.h>

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#ifdef CONFIG_MUSE_POCKET_WATCH
#define MUSE_POCKET_WATCH CONFIG_MUSE_POCKET_WATCH
#else
#define MUSE_POCKET_WATCH 0
#endif
#else
#define MUSE_POCKET_WATCH 1
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Every frame on the LVGL task (muse_ui.c). face_up: the face page is
 * up and calm (no call, no turn, no pushed image). locked: the
 * passcode's locked face is up. */
void muse_watchface_tick(bool face_up, bool locked);

/* The watch is on screen now. */
bool muse_watchface_shown(void);

#ifdef __cplusplus
}
#endif
