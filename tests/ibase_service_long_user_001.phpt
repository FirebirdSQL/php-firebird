--TEST--
ibase_add_user(), ibase_modify_user(), ibase_delete_user() with long names
--SKIPIF--
<?php
include("skipif.inc");
if (get_fb_version() < 30) die('skip needs Firebird 3.0 or later (SEC$USERS)');
?>
--FILE--
<?php

require("interbase.inc");

(function(){
    global $test_base, $user, $password;

    [$server] = strpos($test_base, ':') > 1 ? explode(':', $test_base, 2) : ['localhost'];
    $name = 'PHPT_LONG_USER_' . strtoupper(substr(md5((string) getmypid()), 0, 16));
    $first = str_repeat('F', 32);
    $middle = str_repeat('M', 32);
    $last = str_repeat('L', 32);

    $svc = ibase_service_attach($server, $user, $password);
    var_dump(ibase_add_user($svc, $name, 'secret', $first, $middle, $last));

    $db = ibase_connect($test_base);
    $r = ibase_query($db, "SELECT SEC\$FIRST_NAME, SEC\$MIDDLE_NAME, SEC\$LAST_NAME FROM SEC\$USERS WHERE SEC\$USER_NAME = '$name'");
    var_dump(ibase_fetch_row($r) === [$first, $middle, $last]);
    ibase_free_result($r);
    ibase_commit($db);

    var_dump(ibase_modify_user($svc, $name, 'secret2', $last, $middle, $first));
    $r = ibase_query($db, "SELECT SEC\$FIRST_NAME FROM SEC\$USERS WHERE SEC\$USER_NAME = '$name'");
    var_dump(ibase_fetch_row($r)[0] === $last);
    ibase_free_result($r);
    ibase_commit($db);

    var_dump(ibase_delete_user($svc, $name));
    ibase_service_detach($svc);
})();

?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
