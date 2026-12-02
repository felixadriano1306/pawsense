PAWSENSE LOCAL STARTER
1. Extract the pawsense folder into C:\xampp\htdocs\ (so index.php is directly inside htdocs\pawsense).
2. Start Apache and MySQL in XAMPP.
3. Open http://localhost/phpmyadmin and import database/pawsense.sql.
4. Open http://localhost/pawsense/ . My Pets supports create, read, update and delete even without the ESP32.
5. Edit config/esp32.php with the ESP32 IP and API credentials from your Arduino sketch when ready. Leave URL blank for offline development. Ensure computer and ESP32 share a trusted network.
6. Command history stores web request responses, not actual food delivery or automatic feeding events.
Local single-user prototype only. No login or authorization between users yet. Do not expose to the internet. Device HTTP Basic authentication is not encrypted. PHP cURL and PDO MySQL required. No background data collector. The ESP32 firmware cannot interrupt the two-second motor cycle via its API. Do not use unattended until portions and intervals are validated.
