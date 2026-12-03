#ifndef BOARD_DRIVERS_BOOTKICK_H
#define BOARD_DRIVERS_BOOTKICK_H

#include "board/drivers/drivers.h"

bool bootkick_reset_triggered = false;

#ifdef KEDUA
// Kommu KA2 (Kedua): boot-kick logic from bukapilot release_2 (panda/board/drivers/bootkick.h).
// The upstream logic below relies on read_som_gpio() to see whether the SOM booted. Kedua has no such
// signal (unused_read_som_gpio always returns false), so upstream would always drive BOOT_RESET (PC2 low)
// for 5s, 20s into every ignition-triggered boot, and would raise PC2 on ignition edges while the
// KA2 is already running. Kommu's logic never resets, lets a recent heartbeat always win, and
// ignores ignition edges for the first 25s after the panda starts.
void bootkick_tick(bool ignition, bool recent_heartbeat) {
  static uint8_t boot_counter = 0U;
  static uint8_t bootkick_harness_status_prev = HARNESS_STATUS_NC;
  static bool bootkick_ign_prev = false;
  static BootState boot_state = BOOT_BOOTKICK;
  const bool harness_inserted = (harness.status != bootkick_harness_status_prev) && (harness.status != HARNESS_STATUS_NC);
  boot_counter = (boot_counter < UINT8_MAX) ? (boot_counter + 1U) : UINT8_MAX;

  if (recent_heartbeat) {
    // disable bootkick once openpilot is up
    boot_state = BOOT_STANDBY;
  } else if ((ignition && !bootkick_ign_prev) || harness_inserted) {
    // bootkick on rising edge of ignition or harness insertion, but not in the first 25s
    if (boot_counter > 25U) {
      boot_state = BOOT_BOOTKICK;
    }
  } else {

  }

  // update state
  bootkick_ign_prev = ignition;
  bootkick_harness_status_prev = harness.status;
  current_board->set_bootkick(boot_state);
}
#else
void bootkick_tick(bool ignition, bool recent_heartbeat) {
  static uint8_t waiting_to_boot_countdown = 0;
  static uint8_t boot_reset_countdown = 0;
  static uint8_t bootkick_harness_status_prev = HARNESS_STATUS_NC;
  static bool bootkick_ign_prev = false;
  static BootState boot_state = BOOT_BOOTKICK;
  BootState boot_state_prev = boot_state;
  const bool harness_inserted = (harness.status != bootkick_harness_status_prev) && (harness.status != HARNESS_STATUS_NC);

  if ((ignition && !bootkick_ign_prev) || harness_inserted) {
    // bootkick on rising edge of ignition or harness insertion
    boot_state = BOOT_BOOTKICK;
  } else if (recent_heartbeat) {
    // disable bootkick once openpilot is up
    boot_state = BOOT_STANDBY;
  } else {

  }

  /*
    Ensure SOM boots in case it goes into QDL mode. Reset behavior:
    * shouldn't trigger on the first boot after power-on
    * only try reset once per bootkick, i.e. don't keep trying until booted
    * only try once per panda boot, since openpilot will reset panda on startup
    * once BOOT_RESET is triggered, it stays until countdown is finished
  */
  if (!bootkick_reset_triggered && (boot_state == BOOT_BOOTKICK) && (boot_state_prev == BOOT_STANDBY)) {
    waiting_to_boot_countdown = 20U;
  }
  if (waiting_to_boot_countdown > 0U) {
    if (current_board->read_som_gpio() || (boot_state != BOOT_BOOTKICK)) {
      waiting_to_boot_countdown = 0U;
    } else {
      // try a reset
      if (waiting_to_boot_countdown == 1U) {
        boot_reset_countdown = 5U;
      }
    }
  }

  // handle reset state
  if (boot_reset_countdown > 0U) {
    boot_state = BOOT_RESET;
    bootkick_reset_triggered = true;
  } else {
    if (boot_state == BOOT_RESET) {
      boot_state = BOOT_BOOTKICK;
    }
  }

  // update state
  bootkick_ign_prev = ignition;
  bootkick_harness_status_prev = harness.status;
  if (waiting_to_boot_countdown > 0U) {
    waiting_to_boot_countdown--;
  }
  if (boot_reset_countdown > 0U) {
    boot_reset_countdown--;
  }
  current_board->set_bootkick(boot_state);
}
#endif  // KEDUA

#endif  // BOARD_DRIVERS_BOOTKICK_H
