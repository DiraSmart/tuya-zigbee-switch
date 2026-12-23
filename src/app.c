#include "device_config/config_parser.h"
#include "device_config/device_type.h"
#include "device_config/nvm_items.h"
#include "device_config/reset.h"
#include "hal/nvm.h"
#include "hal/printf_selector.h"
#include "hal/system.h"
#include "hal/timer.h"
#include "hal/zigbee.h"
#include "hal/zigbee_ota.h"
#include "zigbee/battery_cluster.h"
#include "zigbee/general_commands.h"
#include "zigbee/relay_cluster.h"
#include "zigbee/state_sync.h"
#ifdef END_DEVICE
#include "zigbee/poll_control_cluster.h"
#endif

void process_device_type_change() {
    // If device was updated from router to end device or vice versa,
    // we need to do a reset, as the network settings stored by SDK in NVM
    // are not compatible between these device types.
    // Read device type from NVM and compare with current configuration.
    enum device_type_t stored_device_type;
    hal_nvm_status_t   st =
        hal_nvm_read(NV_ITEM_DEVICE_TYPE, sizeof(stored_device_type),
                     (uint8_t *)&stored_device_type);

    if (st != HAL_NVM_SUCCESS) {
        // Unable to read device type from NVM, possibly first boot.
        stored_device_type = CURRENT_DEVICE_TYPE;
        hal_nvm_write(NV_ITEM_DEVICE_TYPE, sizeof(stored_device_type),
                      (uint8_t *)&stored_device_type);
        return;
    }
    if (stored_device_type != CURRENT_DEVICE_TYPE) {
        printf("Device type change detected: %d -> %d\r\n", stored_device_type,
               CURRENT_DEVICE_TYPE);
        // Device type has changed, update NVM and reset device.
        stored_device_type = CURRENT_DEVICE_TYPE;
        hal_nvm_write(NV_ITEM_DEVICE_TYPE, sizeof(stored_device_type),
                      (uint8_t *)&stored_device_type);
        // Perform a factory reset to clear incompatible network settings.
        hal_factory_reset();
        schedule_reboot(2000);
    }
}

// After a power cut all the devices of the house boot at once. Each one waits a
// random time before announcing itself (a broadcast every router repeats) and
// reporting its relays, or they would saturate the mesh together.
#define BOOT_JITTER_MS    30000u
static uint32_t boot_ms       = 0;
static uint32_t boot_delay_ms = 0;

void app_init(void) {
    handle_version_changes();
    state_sync_init(); // before parse_config: it registers the relay endpoints
    parse_config();    // Does most of the setup, including all callbacks
                       // registration
    hal_zigbee_init_ota();
    init_global_attr_write_callback();

    process_device_type_change();

    boot_ms       = hal_millis();
    boot_delay_ms = hal_random_u32() % BOOT_JITTER_MS;
    state_sync_delay_queued(boot_delay_ms);
    hold_reset_window_open();
}

static bool boot_announce_sent = false;

#ifndef END_DEVICE
// Link self-heal / route-refresh watchdog (mains routers only).
//
// While JOINED, periodically re-announce our presence and re-report relay
// state. This keeps the coordinator's address/routing tables fresh and works
// around stale ("sticky") routes, where a device becomes hard to reach even
// though its neighbours are fine. The unicast state report also gives the NWK
// layer a chance to repair a broken route on no-ACK.
//
// Note: this does NOT force a rejoin. A full disconnect (NOT_JOINED) is already
// recovered by the stack, which rejoins with backoff on a detected parent loss. The "joined but silently isolated" case is handled by
// state_sync, which rejoins only after acknowledged reports keep failing --
// evidence-driven, unlike a blind periodic rejoin on a deployed fleet.
//
// The interval gets a random extra each time: after a power cut every device of
// the house boots at once, and the announce is a broadcast, so without it they
// would all flood the mesh together every half hour.
#define LINK_REFRESH_INTERVAL_MS (30u * 60u * 1000u) // 30 min
#define LINK_REFRESH_JITTER_MS   (10u * 60u * 1000u) // plus 0-10 min
static uint32_t last_link_refresh_ms     = 0;
static uint32_t link_refresh_interval_ms = LINK_REFRESH_INTERVAL_MS;

static void link_refresh_restart(void) {
    last_link_refresh_ms     = hal_millis();
    link_refresh_interval_ms = LINK_REFRESH_INTERVAL_MS +
                               hal_random_u32() % LINK_REFRESH_JITTER_MS;
}

#endif

void app_task() {
    // The Telink clock only stays correct if it is read at least once every
    // 268 s, even when nothing below needs it.
    hal_millis();
    hold_reset_window_update();

#ifdef END_DEVICE
    poll_control_cluster_update();
#endif

    // Relay state delivery watchdog: acknowledged reports, retries and link
    // escalation. Keeps Home Assistant on the real state.
    state_sync_task();

    // TODO: add jitter to avoid all devices trying to join at once
    if (hal_zigbee_get_network_status() != HAL_ZIGBEE_NETWORK_JOINED &&
        hal_zigbee_get_network_status() != HAL_ZIGBEE_NETWORK_JOINING &&
        !hal_zigbee_has_network_data()) {
        // Only for a device that belongs to no network. One that lost its
        // network rejoins it by itself (the stack retries with backoff), and
        // steering on it would only broadcast "permit join" to the whole mesh.
        hal_zigbee_start_network_steering();
    }
    if (!boot_announce_sent &&
        (uint32_t)(hal_millis() - boot_ms) >= boot_delay_ms &&
        hal_zigbee_get_network_status() == HAL_ZIGBEE_NETWORK_JOINED) {
        hal_zigbee_send_announce();
        report_all_relay_states(); // re-sync z2m/HA after boot / power restore
        sync_group_apply();        // apply configured 3-way group membership/bindings
        boot_announce_sent = true;
#ifndef END_DEVICE
        link_refresh_restart();
#endif
    }

#ifndef END_DEVICE
    // Periodic presence/route refresh once we are up and running.
    if (boot_announce_sent &&
        hal_zigbee_get_network_status() == HAL_ZIGBEE_NETWORK_JOINED &&
        (uint32_t)(hal_millis() - last_link_refresh_ms) >=
            link_refresh_interval_ms) {
        hal_zigbee_send_announce();
        report_all_relay_states();
        link_refresh_restart();
    }
#endif
}
