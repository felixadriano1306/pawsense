<?php
session_set_cookie_params(['httponly'=>true,'samesite'=>'Strict']);
session_start();
if (!isset($_SESSION['csrf'])) $_SESSION['csrf'] = bin2hex(random_bytes(32));
function e($v){return htmlspecialchars((string)$v, ENT_QUOTES, 'UTF-8');}
function verifyCsrf(){if (!hash_equals($_SESSION['csrf'], (string)($_POST['csrf'] ?? ''))) {http_response_code(403); exit('Invalid request token');}}
function requireLogin($json=false){if(empty($_SESSION['user_id'])){if($json){http_response_code(401);header('Content-Type: application/json');echo json_encode(['message'=>'Sign in required']);}else{header('Location: login.php');}exit;}return (int)$_SESSION['user_id'];}
