<?php
require __DIR__.'/../config/bootstrap.php';
requireLogin(true);
require __DIR__.'/../config/esp32.php';
header('Content-Type: application/json'); header('Cache-Control: no-store');
function respond($code,$data){http_response_code($code); echo json_encode($data);exit;}
$action=$_SERVER['REQUEST_METHOD']==='GET'?'status':($_POST['action']??'');
if ($_SERVER['REQUEST_METHOD']!=='GET') {if ($_SERVER['REQUEST_METHOD']!=='POST') respond(405,['message'=>'Method not allowed']); verifyCsrf();}
$routes=['status'=>'/api/status','feed'=>'/api/feed','manual'=>'/api/mode','automatic'=>'/api/mode','stop'=>'/api/stop'];
if(!isset($routes[$action])) respond(400,['message'=>'Unknown command']);
if(ESP32_URL==='') respond(503,['message'=>'Development mode: configure ESP32_URL in config/esp32.php to connect.']);
if(!function_exists('curl_init')) respond(500,['message'=>'Enable PHP cURL extension']);
$c=curl_init(rtrim(ESP32_URL,'/').$routes[$action]);
curl_setopt_array($c,[CURLOPT_RETURNTRANSFER=>true,CURLOPT_CONNECTTIMEOUT=>2,CURLOPT_TIMEOUT=>5,CURLOPT_HTTPAUTH=>CURLAUTH_BASIC,CURLOPT_USERPWD=>ESP32_USER.':'.ESP32_PASSWORD]);
if($action!=='status'){curl_setopt($c,CURLOPT_POST,true);curl_setopt($c,CURLOPT_POSTFIELDS,in_array($action,['manual','automatic'])?http_build_query(['mode'=>$action]):'');}
$body=curl_exec($c);$code=curl_getinfo($c,CURLINFO_HTTP_CODE);curl_close($c);
$data=is_string($body)?json_decode($body,true):null;
if(!is_array($data)) {$code=502;$data=['message'=>'No valid ESP32 response; command outcome may be unknown.'];}
if($action!=='status'){require __DIR__.'/../config/database.php';$pdo->prepare('INSERT INTO feeding_history(action,result) VALUES(?,?)')->execute([$action,substr($data['message']??'Response received',0,255)]);}
if($action==='status' && $code===200 && isset($data['bowl_status'],$data['food_status'],$data['water_status'],$data['feeding_count'])){require __DIR__.'/../config/database.php'; $pdo->prepare('INSERT INTO sensor_readings(bowl_status,food_status,food_distance,water_status,feeding_count) SELECT ?,?,?,?,? WHERE NOT EXISTS (SELECT 1 FROM sensor_readings WHERE recorded_at > NOW() - INTERVAL 60 SECOND)')->execute([$data['bowl_status'],$data['food_status'],$data['food_distance']??null,$data['water_status'],(int)$data['feeding_count']]);}
respond($code>=200&&$code<=599?$code:502,$data);
