--TEST--
ibase_restore(): by default (IBASE_LEGACY_RESTORE_ARGS) the database first and the backup file second, as code that works today passes them
--SKIPIF--
<?php
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

var_dump(IBASE_LEGACY_RESTORE_ARGS, (bool) (ini_get('ibase.legacy_flags') & IBASE_LEGACY_RESTORE_ARGS));

[$server, $path] = strpos($test_base, ':') > 1 ? explode(':', $test_base, 2) : ['localhost', $test_base];
$backup = "$path.fbk";
$restored = "$path.restored.fdb";

$svc = ibase_service_attach($server, $user, $password);
var_dump(ibase_backup($svc, $path, $backup, 0, true) !== false);
var_dump(ibase_restore($svc, $restored, $backup, IBASE_RES_CREATE, true) !== false);
ibase_service_detach($svc);

$db = ibase_connect("$server:$restored");
$r = ibase_query($db, "SELECT I, C FROM TEST1");
var_dump(ibase_fetch_row($r));
ibase_free_result($r);
ibase_commit($db);
ibase_drop_db($db);

?>
--EXPECT--
int(4)
bool(true)
bool(true)
bool(true)
array(2) {
  [0]=>
  int(1)
  [1]=>
  string(32) "test table not created with isql"
}
