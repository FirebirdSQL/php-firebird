--TEST--
Service functions with long paths: ibase_backup(), ibase_restore(), ibase_maintain_db()
--SKIPIF--
<?php
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

[$server, $path] = strpos($test_base, ':') > 1 ? explode(':', $test_base, 2) : ['localhost', $test_base];
/* the same directory, named with more than 200 bytes */
$long = dirname($path) . str_repeat('/.', 100) . '/' . basename($path);
$backup = "$long.fbk";
$restored = "$long.restored.fdb";
var_dump(strlen($restored) > 200);

$svc = ibase_service_attach($server, $user, $password);
var_dump(ibase_backup($svc, $long, $backup, 0, true) !== false);
// the database first: the default order, IBASE_LEGACY_RESTORE_ARGS
var_dump(ibase_restore($svc, $restored, $backup, IBASE_RES_CREATE, true) !== false);
var_dump(ibase_maintain_db($svc, $restored, IBASE_PRP_SWEEP_INTERVAL, 12345));
ibase_service_detach($svc);

$db = ibase_connect("$server:$path.restored.fdb");
$r = ibase_query($db, "SELECT MON\$SWEEP_INTERVAL FROM MON\$DATABASE");
var_dump(ibase_fetch_row($r)[0]);
ibase_free_result($r);
$r = ibase_query($db, "SELECT I FROM TEST1");
var_dump(ibase_fetch_row($r)[0]);
ibase_free_result($r);
ibase_commit($db);
ibase_drop_db($db);

?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
int(12345)
int(1)
