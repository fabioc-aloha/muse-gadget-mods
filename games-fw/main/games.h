/* Shared hooks between main.c (launcher, power task) and the
 * games. A game registers its top-button (PWR) handler in start()
 * and clears it (NULL) in stop(); main.c's power task invokes it
 * on the PWR down edge while a game is active and the screen is
 * on. It mirrors the cartridges' primary-button events. */
#pragma once

void games_set_primary_cb(void (*cb)(void));
