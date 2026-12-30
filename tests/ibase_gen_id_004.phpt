--TEST--
ibase_gen_id(): values outside 32-bit integer range return string
--SKIPIF--
<?php
include("skipif.inc");
if (PHP_INT_SIZE != 4) die("skip needs 32-bit PHP");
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

    var_dump(ibase_gen_id($name, PHP_INT_MAX, $db));
    var_dump(ibase_gen_id($name, PHP_INT_MAX, $db));
    var_dump(ibase_gen_id($name, PHP_INT_MIN, $db));
    var_dump(ibase_gen_id($name, PHP_INT_MIN, $db));
    var_dump(ibase_gen_id($name, PHP_INT_MIN, $db));

    ibase_close($db);
})();

?>
--EXPECT--
int(2147483647)
string(10) "4294967294"
int(2147483646)
int(-2)
string(11) "-2147483650"
