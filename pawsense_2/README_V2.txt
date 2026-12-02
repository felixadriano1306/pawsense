PAWSENSE V2 - update for existing XAMPP installation
1. Export pawsense in phpMyAdmin as a backup; copy your existing htdocs/pawsense folder somewhere outside htdocs.
2. In phpMyAdmin import database/upgrade_v2.sql (UTF-8). It adds tables and a nullable user_id column without deleting existing pets or history. Requires XAMPP MariaDB with ADD COLUMN IF NOT EXISTS support.
3. Copy the new pawsense folder into C:\xampp\htdocs and allow replacement. If you already set config/esp32.php or database.php, restore those settings from backup.
4. Open http://localhost/pawsense/ and create the first owner account. Existing unassigned pets are assigned to this owner. Subsequent visits require login. This is a single-owner local prototype, not multi-tenant public hosting.
5. Test pet CRUD, settings CRUD, sign out and sign in. Preferences are saved only, not automatically applied. Use dashboard buttons to change the live device mode.
6. To connect hardware, set ESP32_URL, ESP32_USER, ESP32_PASSWORD in config/esp32.php. Keep both devices on the same LAN. Do not expose the app or device API publicly. Firmware uses HTTP Basic authentication (not encrypted).
7. Sensor history is sampled on dashboard/alerts page polling, not continuous background logging. Command history records requests and responses; automatic feeding events are not individually persisted. Motor duration and cooldown are controlled by firmware. Alerts are live, not stored. No exact food consumption measurement.
8. Keep the device supervised and calibrate food portions before actual use. Stop request is not an immediate physical emergency stop.
