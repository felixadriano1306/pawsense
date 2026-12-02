<?php
require __DIR__.'/config/bootstrap.php';if($_SERVER['REQUEST_METHOD']!=='POST'){http_response_code(405);exit;}verifyCsrf();$_SESSION=[];session_destroy();header('Location: login.php');exit;
