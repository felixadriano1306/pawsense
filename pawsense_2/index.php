
<?php

require __DIR__.'/config/bootstrap.php';
require __DIR__.'/config/database.php';

$uid = requireLogin();

$tab = $_GET['tab'] ?? 'dashboard';

$error = '';

// =====================================
// CRUD OPERATIONS
// =====================================

if ($_SERVER['REQUEST_METHOD'] === 'POST') {

    verifyCsrf();

    if ($tab === 'settings') {
        require __DIR__.'/config/save_settings.php';
    }

    $action = $_POST['action'] ?? '';

    $id = filter_var(
        $_POST['id'] ?? 0,
        FILTER_VALIDATE_INT
    );

    // DELETE PET

    if ($action === 'delete' && $id > 0) {

        $pdo->prepare(
            'DELETE FROM pets WHERE id=? AND user_id=?'
        )->execute([$id, $uid]);

        header('Location: index.php?tab=pets');
        exit;
    }

    // CREATE AND UPDATE PET

    if (in_array($action, ['create', 'update'], true)) {

        $name = trim($_POST['name'] ?? '');
        $species = trim($_POST['species'] ?? '');
        $breed = trim($_POST['breed'] ?? '');
        $age = trim($_POST['age'] ?? '');

        if (
            !$name ||
            !$species ||
            strlen($name) > 80 ||
            strlen($species) > 60 ||
            strlen($breed) > 80 ||
            (
                $age !== '' &&
                (
                    !is_numeric($age) ||
                    $age < 0 ||
                    $age > 100
                )
            ) ||
            ($action === 'update' && !$id)
        ) {

            $error = 'Please provide valid pet information.';
            $tab = 'pets';

        } else {

            $values = [
                $name,
                $species,
                $breed,
                $age === '' ? null : $age
            ];

            if ($action === 'create') {

                $pdo->prepare(
                    'INSERT INTO pets
                    (name,species,breed,age,user_id)
                    VALUES(?,?,?,?,?)'
                )->execute(
                    array_merge($values, [$uid])
                );

            } else {

                $values[] = $id;
                $values[] = $uid;

                $pdo->prepare(
                    'UPDATE pets
                    SET name=?,species=?,breed=?,age=?
                    WHERE id=? AND user_id=?'
                )->execute($values);
            }

            header('Location: index.php?tab=pets');
            exit;
        }
    }
}

// =====================================
// GET PET PROFILES
// =====================================

$s = $pdo->prepare(
    'SELECT * FROM pets
    WHERE user_id=?
    ORDER BY id DESC'
);

$s->execute([$uid]);

$pets = $s->fetchAll();

$edit = null;

if ($tab === 'pets' && isset($_GET['edit'])) {

    $s = $pdo->prepare(
        'SELECT * FROM pets
        WHERE id=? AND user_id=?'
    );

    $s->execute([
        (int) $_GET['edit'],
        $uid
    ]);

    $edit = $s->fetch();
}

// =====================================
// COMMAND HISTORY
// =====================================

$history = $pdo->query(
    'SELECT * FROM feeding_history
    ORDER BY id DESC LIMIT 100'
)->fetchAll();

// =====================================
// SVG ICONS
// =====================================

function pawIcon($name) {

    $icons = [

        'paw' =>
            '<circle cx="11" cy="4" r="2"/>
             <circle cx="18" cy="7" r="2"/>
             <circle cx="20" cy="13" r="2"/>
             <circle cx="4" cy="9" r="2"/>
             <path d="M8 12c-4 2-5 6-2 8
             3 2 5-1 7-1s4 2 6-1
             -1-7-5-8-3-1-6 2Z"/>',

        'dashboard' =>
            '<rect x="3" y="3" width="7" height="7" rx="1"/>
             <rect x="14" y="3" width="7" height="7" rx="1"/>
             <rect x="3" y="14" width="7" height="7" rx="1"/>
             <rect x="14" y="14" width="7" height="7" rx="1"/>',

        'food' =>
            '<path d="M4 3v7a3 3 0 0 0 6 0V3
             M7 3v19
             M19 3c-4 2-5 6-5 10h5
             M19 3v19"/>',

        'storage' =>
            '<path d="m12 3 9 5-9 5-9-5 9-5Z
             M3 8v9l9 5 9-5V8
             M12 13v9
             M7.5 5.5l9 5"/>',

        'water' =>
            '<path d="M12 3c3 5 7 9 7 13
             a7 7 0 0 1-14 0
             c0-4 4-8 7-13Z"/>
             <path d="M8 16a4 4 0 0 0 4 4"/>',

        'settings' =>
            '<circle cx="12" cy="12" r="3"/>
             <path d="m9 3-1 3-3 1-2 3
             2 2-1 4 3 2 3-1
             2 4 3-1 1-3 3-1
             2-3-2-2 1-4-3-2-3 1
             -2-3Z"/>',

        'history' =>
            '<path d="M3 12a9 9 0 1 1 3 7
             M3 4v8h8"/>
             <path d="M12 7v5l3 2"/>',

        'analytics' =>
            '<path d="M3 20h18
             M6 17v-5
             M12 17V8
             M18 17V3"/>
             <path d="m3 9 6-4 4 1 7-4"/>',

        'bell' =>
            '<path d="M18 8a6 6 0 0 0-12 0
             c0 7-3 8-3 9h18
             c0-1-3-2-3-9
             M10 21h4"/>',

        'logout' =>
            '<path d="M10 3H4v18h6
             M9 12h12
             M17 8l4 4-4 4"/>',

        'arrow' =>
            '<path d="M4 12h16
             M14 6l6 6-6 6"/>',

        'stop' =>
            '<rect x="6" y="6" width="12" height="12" rx="2"/>'
    ];

    $content = $icons[$name] ?? $icons['paw'];

    return '<svg xmlns="http://www.w3.org/2000/svg"
        viewBox="0 0 24 24"
        fill="none"
        stroke="currentColor"
        stroke-width="1.7"
        stroke-linecap="round"
        stroke-linejoin="round"
        aria-hidden="true">'
        .$content.
        '</svg>';
}

$navigation = [

    'dashboard' => ['Dashboard', 'dashboard'],

    'pets' => ['My pets', 'paw'],

    'history' => ['Command history', 'history'],

    'settings' => ['Feeding settings', 'settings'],

    'analytics' => ['Sensor history', 'analytics'],

    'alerts' => ['Alerts', 'bell']
];

?>

<!DOCTYPE html>

<html lang="en">

<head>

    <meta charset="utf-8">

    <meta name="viewport"
          content="width=device-width, initial-scale=1">

    <meta name="csrf"
          content="<?=e($_SESSION['csrf'])?>">

    <title>PawSense | Smart Pet Care</title>

    <link rel="stylesheet"
          href="assets/style.css?v=4">

</head>

<body>

<!-- =================================
     SIDEBAR
================================== -->

<aside>

    <div class="brand">

        <?=pawIcon('paw')?>

        <span>PawSense</span>

    </div>

    <small>SMART PET CARE STATION</small>

    <div class="sidebar-divider"></div>

    <nav>

        <?php foreach ($navigation as $key => $item): ?>

            <a
                class="<?=$tab === $key ? 'active' : ''?>"
                href="?tab=<?=$key?>">

                <?=pawIcon($item[1])?>

                <span><?=e($item[0])?></span>

            </a>

        <?php endforeach; ?>

    </nav>

    <p class="owner">

        Signed in as<br>

        <strong><?=e($_SESSION['name'])?></strong>

    </p>

    <form method="post" action="logout.php">

        <input type="hidden"
               name="csrf"
               value="<?=e($_SESSION['csrf'])?>">

        <button type="submit" class="secondary">

            Sign out

        </button>

    </form>

    <footer>

        <div class="sidebar-divider"></div>

        <strong>SDG 12</strong><br>

        Responsible consumption<br>
        Local development prototype

    </footer>

</aside>

<!-- =================================
     MAIN CONTENT
================================== -->

<main>

<?php if ($tab === 'pets'): ?>

<!-- =================================
     PET MANAGEMENT
================================== -->

<header>

    <p class="eyebrow">PET MANAGEMENT</p>

    <h1>My pets</h1>

    <p>Create, view, edit and remove pet profiles.</p>

</header>

<section class="panel">

    <h2><?=$edit ? 'Edit pet' : 'Add a pet'?></h2>

    <?php if ($error): ?>

        <p class="error"><?=e($error)?></p>

    <?php endif; ?>

    <form method="post"
          action="?tab=pets"
          class="petform">

        <input type="hidden"
               name="csrf"
               value="<?=e($_SESSION['csrf'])?>">

        <input type="hidden"
               name="action"
               value="<?=$edit ? 'update' : 'create'?>">

        <input type="hidden"
               name="id"
               value="<?=e($edit['id'] ?? '')?>">

        <label>

            Name

            <input required
                   maxlength="80"
                   name="name"
                   value="<?=e($edit['name'] ?? '')?>">

        </label>

        <label>

            Species

            <input required
                   maxlength="60"
                   name="species"
                   placeholder="Dog, cat..."
                   value="<?=e($edit['species'] ?? '')?>">

        </label>

        <label>

            Breed

            <input maxlength="80"
                   name="breed"
                   value="<?=e($edit['breed'] ?? '')?>">

        </label>

        <label>

            Age (years)

            <input type="number"
                   min="0"
                   max="100"
                   step="0.01"
                   name="age"
                   value="<?=e($edit['age'] ?? '')?>">

        </label>

        <div>

            <button type="submit">

                <?=$edit ? 'Save changes' : 'Add pet'?>

            </button>

            <?php if ($edit): ?>

                <a href="?tab=pets">Cancel</a>

            <?php endif; ?>

        </div>

    </form>

</section>

<section class="panel">

    <h2>Pet profiles · <?=count($pets)?></h2>

    <div class="tablewrap">

        <table>

            <thead>

                <tr>

                    <th>Name</th>
                    <th>Species</th>
                    <th>Breed</th>
                    <th>Age</th>
                    <th>Actions</th>

                </tr>

            </thead>

            <tbody>

                <?php foreach ($pets as $p): ?>

                    <tr>

                        <td><?=e($p['name'])?></td>

                        <td><?=e($p['species'])?></td>

                        <td><?=e($p['breed'])?></td>

                        <td><?=e($p['age'] ?? '—')?></td>

                        <td>

                            <a href="?tab=pets&edit=<?=(int)$p['id']?>">
                                Edit
                            </a>

                            <form class="inline"
                                  method="post"
                                  action="?tab=pets"
                                  onsubmit="return confirm('Delete this pet profile?')">

                                <input type="hidden"
                                       name="csrf"
                                       value="<?=e($_SESSION['csrf'])?>">

                                <input type="hidden"
                                       name="action"
                                       value="delete">

                                <input type="hidden"
                                       name="id"
                                       value="<?=(int)$p['id']?>">

                                <button class="danger">
                                    Delete
                                </button>

                            </form>

                        </td>

                    </tr>

                <?php endforeach; ?>

            </tbody>

        </table>

        <?php if (!$pets): ?>

            <p>No pets yet. Add your first pet above.</p>

        <?php endif; ?>

    </div>

</section>

<!-- =================================
     COMMAND HISTORY
================================== -->

<?php elseif ($tab === 'history'): ?>

<header>

    <p class="eyebrow">ACTIVITY</p>

    <h1>Command history</h1>

    <p>
        Records web commands and API responses,
        not confirmed food delivery.
    </p>

</header>

<section class="panel tablewrap">

    <table>

        <thead>

            <tr>

                <th>Time</th>
                <th>Action</th>
                <th>Response</th>

            </tr>

        </thead>

        <tbody>

            <?php foreach ($history as $h): ?>

                <tr>

                    <td><?=e($h['created_at'])?></td>

                    <td><?=e($h['action'])?></td>

                    <td><?=e($h['result'])?></td>

                </tr>

            <?php endforeach; ?>

        </tbody>

    </table>

    <?php if (!$history): ?>

        <p>No commands recorded.</p>

    <?php endif; ?>

</section>

<!-- =================================
     OTHER APPLICATION PAGES
================================== -->

<?php elseif (
    in_array(
        $tab,
        ['settings', 'analytics', 'alerts'],
        true
    )
): ?>

    <?php require __DIR__.'/views/'.$tab.'.php'; ?>

<!-- =================================
     NEW DASHBOARD
================================== -->

<?php else: ?>

<!-- WELCOME BANNER -->

<header class="hero">

    <div>

        <p class="eyebrow">
            PAWSENSE / LIVE STATION
        </p>

        <h1>Good care starts here.</h1>

        <p>Monitor your pet's daily essentials.</p>

        <div class="hero-status">

            <span id="connection" class="pill">
                Connecting...
            </span>

            <small id="last-updated">
                Waiting for readings
            </small>

        </div>

    </div>

    <div class="hero-art">

        <?=pawIcon('paw')?>

    </div>

</header>

<!-- =================================
     SENSOR CARDS
================================== -->

<div class="metrics">

    <!-- FOOD BOWL -->

    <article>

        <div class="metric-icon">

            <?=pawIcon('food')?>

        </div>

        <span>FOOD BOWL</span>

        <strong id="bowl">—</strong>

        <small>IR food bowl sensor</small>

    </article>

    <!-- FOOD STORAGE -->

    <article>

        <div class="metric-icon">

            <?=pawIcon('storage')?>

        </div>

        <span>FOOD STORAGE</span>

        <strong id="food">—</strong>

        <small id="distance">
            Ultrasonic sensor
        </small>

        <div class="level-track"
             role="img"
             aria-label="Approximate food storage level">

            <div id="food-level"></div>

        </div>

    </article>

    <!-- WATER LEVEL -->

    <article>

        <div class="metric-icon water-icon">

            <?=pawIcon('water')?>

        </div>

        <span>WATER LEVEL</span>

        <strong id="water">—</strong>

        <small>Float switch sensor</small>

    </article>

    <!-- FEEDER MOTOR -->

    <article>

        <div class="metric-icon">

            <?=pawIcon('settings')?>

        </div>

        <span>FEEDER MOTOR</span>

        <strong id="servo">—</strong>

        <small id="count">
            Dispensing cycles
        </small>

    </article>

</div>

<!-- =================================
     FEEDING AND ALERTS
================================== -->

<div class="dashboard-grid">

    <!-- FEEDING CONTROLS -->

    <section class="panel">

        <p class="eyebrow">STATION CONTROL</p>

        <h2>Feeding controls</h2>

        <p>

            Current mode:

            <strong id="mode">—</strong>

        </p>

        <div class="mode-actions">

            <button
                type="button"
                data-action="automatic"
                aria-pressed="false"
                disabled>

                Automatic

            </button>

            <button
                type="button"
                data-action="manual"
                aria-pressed="false"
                disabled>

                Manual

            </button>

        </div>

        <div class="dispense-area">

            <button
                type="button"
                data-action="feed"
                disabled>

                <?=pawIcon('food')?>

                Dispense food

            </button>

            <small>
                One two-second dispensing cycle per request.
            </small>

        </div>

        <button
            type="button"
            data-action="stop"
            class="stop-button"
            disabled>

            Disable automatic feeding

        </button>

        <p id="message" role="status">

            Waiting for device status.

        </p>

        <small class="control-note">

            Supervise food dispensing.
            The current firmware cannot interrupt
            an active two-second cycle.

        </small>

    </section>

    <!-- LIVE ALERTS -->

    <section class="panel">

        <div class="panel-heading">

            <div>

                <p class="eyebrow">
                    STATION HEALTH
                </p>

                <h2>Live alerts</h2>

            </div>

            <?=pawIcon('bell')?>

        </div>

        <div id="live-alerts">

            <div class="alert-line">

                Waiting for sensor readings...

            </div>

        </div>

        <a href="?tab=alerts">

            View all alerts &rarr;

        </a>

    </section>

</div>

<!-- =================================
     PET PROFILE SUMMARY
================================== -->

<section class="panel pet-summary">

    <div class="pet-summary-info">

        <div class="pet-avatar">

            <?=pawIcon('paw')?>

        </div>

        <div>

            <h2>My pet profiles</h2>

            <p>

                <?=count($pets)?>

                <?=count($pets) === 1
                    ? 'registered pet'
                    : 'registered pets'?>

            </p>

        </div>

    </div>

    <a class="link-button" href="?tab=pets">

        Manage pet profiles &rarr;

    </a>

</section>

<!-- DASHBOARD JAVASCRIPT -->

<script src="assets/dashboard.js?v=4" defer></script>

<?php endif; ?>

</main>

</body>

</html>
