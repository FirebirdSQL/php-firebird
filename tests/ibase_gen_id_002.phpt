--TEST--
ibase_gen_id(): large increments
--SKIPIF--
<?php
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

(function(){
    global $test_base;

    $db = ibase_connect($test_base);

    $name = 'X';
    ibase_query($db, "CREATE SEQUENCE $name");
    ibase_commit_ret($db);

    $initial = 1;
    var_dump(ibase_gen_id($name, $initial, $db));
    var_dump(ibase_gen_id($name, PHP_INT_MAX - $initial, $db) === PHP_INT_MAX);
    var_dump(ibase_gen_id($name, PHP_INT_MIN + $initial, $db));

    ibase_close($db);
})();

?>
--EXPECTF--
int(1)
bool(true)
int(0)
