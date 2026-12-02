
const $ = id => document.getElementById(id);

let busy = false;
let online = false;
let refreshing = false;

// =====================================
// BUTTON CONTROLS
// =====================================

function buttons() {
    document.querySelectorAll('[data-action]').forEach(b => {

        // Keep dispensing available regardless
        // of bowl status or feeding mode.
        b.disabled = busy || !online;

    });
}

// =====================================
// UPDATE TEXT SAFELY
// =====================================

function setText(id, value) {
    const element = $(id);

    if (element) {
        element.textContent = value;
    }
}

// =====================================
// SENSOR STATUS COLORS
// =====================================

function updateColor(id, status) {

    const element = $(id);

    if (!element) return;

    element.classList.remove(
        'metric-ok',
        'metric-warn',
        'metric-bad'
    );

    const value = String(status).toUpperCase();

    if ([
        'FULL',
        'SUFFICIENT',
        'HAS FOOD'
    ].includes(value)) {

        element.classList.add('metric-ok');

    } else if ([
        'LOW',
        'MODERATE',
        'NEARLY EMPTY'
    ].includes(value)) {

        element.classList.add('metric-warn');

    } else if ([
        'EMPTY',
        'SENSOR ERROR'
    ].includes(value)) {

        element.classList.add('metric-bad');
    }
}

// =====================================
// FOOD STORAGE INDICATOR
// =====================================

function updateFoodLevel(status) {

    const bar = $('food-level');

    if (!bar) return;

    const levels = {
        'FULL': 100,
        'MODERATE': 65,
        'LOW': 30,
        'NEARLY EMPTY': 10,
        'EMPTY': 0,
        'SENSOR ERROR': 0
    };

    bar.style.width = (levels[status] ?? 0) + '%';

    if (status === 'FULL') {

        bar.style.background = '#36946e';

    } else if (status === 'MODERATE') {

        bar.style.background = '#d6a23c';

    } else {

        bar.style.background = '#d97745';
    }
}

// =====================================
// HIGHLIGHT ACTIVE MODE
// =====================================

function updateMode(mode) {

    document.querySelectorAll(
        '[data-action="automatic"], [data-action="manual"]'
    ).forEach(button => {

        const active =
            button.dataset.action.toUpperCase() ===
            String(mode).toUpperCase();

        button.setAttribute('aria-pressed', active);

        button.classList.toggle(
            'active-mode',
            active
        );
    });
}

// =====================================
// LIVE ALERTS
// =====================================

function updateAlerts(s) {

    const container = $('live-alerts');

    if (!container) return;

    container.replaceChildren();

    function addAlert(message, type = '') {

        const alert = document.createElement('div');

        alert.className = 'alert-line ' + type;
        alert.textContent = message;

        container.appendChild(alert);
    }

    if (s.bowl_status === 'EMPTY') {

        addAlert('⚠ Food bowl is empty.');

    } else {

        addAlert('✓ Food is available in the bowl.', 'ok');
    }

    if (s.food_status === 'EMPTY') {

        addAlert('⚠ Refill the food storage container.');

    } else if (
        s.food_status === 'LOW' ||
        s.food_status === 'NEARLY EMPTY'
    ) {

        addAlert('⚠ Food storage is running low.');

    } else if (s.food_status === 'SENSOR ERROR') {

        addAlert('⚠ Check the ultrasonic sensor.');
    }

    if (s.water_status === 'LOW') {

        addAlert('⚠ Refill the water container.');

    } else if (s.water_status === 'SUFFICIENT') {

        addAlert('✓ Water level is sufficient.', 'ok');
    }
}

// =====================================
// REFRESH LIVE SENSOR DATA
// =====================================

async function refresh() {

    if (busy || refreshing) return;

    refreshing = true;

    try {

        const response = await fetch(
            'api/device.php',
            { cache: 'no-store' }
        );

        const s = await response.json();

        if (!response.ok) {

            throw new Error(
                s.message || 'Device unavailable'
            );
        }

        if (busy) return;

        online = true;

        // CONNECTION STATUS

        setText('connection', '● Device online');

        $('connection')?.classList.remove('offline');

        // SENSOR READINGS

        setText('bowl', s.bowl_status);
        setText('food', s.food_status);
        setText('water', s.water_status);
        setText('servo', s.servo_status);

        setText(
            'distance',
            s.food_distance == null
                ? 'Invalid reading'
                : Number(s.food_distance).toFixed(2) + ' cm'
        );

        setText(
            'count',
            s.feeding_count + ' completed cycles'
        );

        setText('mode', s.feeding_mode);

        // Keep compatibility with old HTML

        setText('cooldown', 'Disabled');

        // LAST UPDATED TIME

        setText(
            'last-updated',
            'Last updated: ' +
            new Date().toLocaleTimeString()
        );

        // UPDATE STATUS COLORS

        updateColor('bowl', s.bowl_status);
        updateColor('food', s.food_status);
        updateColor('water', s.water_status);

        // UPDATE VISUAL ELEMENTS

        updateFoodLevel(s.food_status);
        updateMode(s.feeding_mode);
        updateAlerts(s);

        buttons();

    } catch (error) {

        if (busy) return;

        online = false;

        setText('connection', '● Device offline');

        $('connection')?.classList.add('offline');

        [
            'bowl',
            'food',
            'water',
            'servo',
            'mode'
        ].forEach(id => setText(id, '—'));

        setText('distance', 'Unavailable');
        setText('count', 'Unavailable');
        setText('message', error.message);

        const bar = $('food-level');

        if (bar) {
            bar.style.width = '0';
        }

        const alerts = $('live-alerts');

        if (alerts) {
            alerts.textContent = 'Device unavailable.';
        }

        buttons();

    } finally {

        refreshing = false;
    }
}

// =====================================
// SEND COMMAND TO ESP32
// =====================================

async function sendCommand(action) {

    const response = await fetch(
        'api/device.php',
        {
            method: 'POST',

            body: new URLSearchParams({

                action: action,

                csrf: document.querySelector(
                    'meta[name="csrf"]'
                ).content

            })
        }
    );

    const data = await response.json();

    if (!response.ok || data.success === false) {

        const error = new Error(
            data.message || 'Command rejected'
        );

        error.rejected = response.status < 500;
        throw error;
    }

    return data;
}

// =====================================
// HANDLE FEEDING BUTTONS
// =====================================

document.querySelectorAll('[data-action]')
    .forEach(button => {

        button.addEventListener('click', async () => {

            if (busy || !online) return;

            const action = button.dataset.action;

            // Confirm dispensing for safety

            if (
                ['feed', 'automatic'].includes(action) &&
                !confirm('Allow food dispensing?')
            ) {

                return;
            }

            busy = true;

            buttons();

            setText(
                'message',
                'Sending command to PawSense...'
            );

            try {

                // Manual dispensing is always accessible.
                // Switch to manual mode before feeding.

                if (action === 'feed') {

                    await sendCommand('manual');

                    updateMode('MANUAL');

                    setText('mode', 'MANUAL');

                    const result = await sendCommand('feed');

                    setText(
                        'message',
                        result.message ||
                        'Feeding request accepted.'
                    );

                } else {

                    const result = await sendCommand(action);

                    setText(
                        'message',
                        result.message ||
                        'Command accepted.'
                    );
                }

            } catch (error) {

                setText(
                    'message',
                    error.rejected
                        ? error.message
                        : 'Command outcome unknown. Check the device before retrying.'
                );

            } finally {

                busy = false;

                buttons();

                refresh();
            }

        });
    });

// =====================================
// START DASHBOARD
// =====================================

buttons();

refresh();

setInterval(refresh, 3000);
