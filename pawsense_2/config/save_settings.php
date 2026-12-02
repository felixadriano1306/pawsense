<?php
$action=$_POST['action']??'';$id=(int)($_POST['id']??0);
if($action==='delete_setting'){$pdo->prepare('DELETE FROM feeding_settings WHERE id=? AND user_id=?')->execute([$id,$uid]);}
elseif(in_array($action,['create_setting','update_setting'],true)){$name=trim($_POST['name']??'');$mode=$_POST['mode']??'';$notes=trim($_POST['notes']??'');if(!$name||strlen($name)>80||strlen($notes)>255||!in_array($mode,['manual','automatic'],true)){ $error='Invalid preference.';return; }if($action==='create_setting'){$pdo->prepare('INSERT INTO feeding_settings(user_id,name,preferred_mode,notes) VALUES(?,?,?,?)')->execute([$uid,$name,$mode,$notes]);}else{$pdo->prepare('UPDATE feeding_settings SET name=?,preferred_mode=?,notes=? WHERE id=? AND user_id=?')->execute([$name,$mode,$notes,$id,$uid]);}}
header('Location: index.php?tab=settings');exit;
