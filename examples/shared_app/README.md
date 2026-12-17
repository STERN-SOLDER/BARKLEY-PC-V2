# Future S3 application integration

This is a source skeleton, not a BIN or an installed application. Do not overwrite
existing src/apps with it. Give a new app a distinct stable role/ID/version and
an explicit source filter based on image_viewer_s3. Link app_boot, hardware,
keypad, s3_board, status_led, system_ui, system_tft, system_settings,
network_service, clock_service and battery_service. Keep all image/memory guards.
Add sleep_service/sleep_stats only if the app explicitly exposes shared sleep.

Use the actual shared headers and service APIs; do not copy the motor/charger/
encoder drivers. Study SYSTEM_SERVICES_EN.md revision7 and INPUT_SYSTEM_REV05_EN.md.
Encoder feedback is owned by Keypad; do not duplicate it in app navigation.
A normal app calls other managed resource requests only on state changes and cleans
up its own leases on exit. Recheck settings revision and redraw with UITheme.
Network state runs through SystemUI; do not independently initialize WiFi/BLE
for unrelated background indicators. The standalone shell is not running.

STERN OS0.8.16+: before initDisplays(), call
`SystemSettings::useApplicationSettings("bpc-yourapp")`. The app reads only the
shared theme, encoder/haptics and battery policy from the frozen schema4 record.
Media apps use `SharedAudio::volume(ownFallback)` at startup. Optional private
`sys_menu_size`, `sys_led`, `sys_led_level`, `sys_wifi` keys live in the app's own
namespace. App code must never copy the master Config into its own settings or
write shell sound effects. Shell-only settings use separate records/keys; future
OS edits must not change this record's size/schema or force app rebuilds.
