--TEST--
ibase_gen_id(): long sequence names and large increments
--SKIPIF--
<?php
include("skipif.inc");
if (get_fb_version() < 40) die("skip needs Firebird 4.0 or later (names of 63 characters)");
if (PHP_INT_SIZE < 8) die("skip needs 64-bit integers");
?>
--FILE--
<?php

require("interbase.inc");

$db = ibase_connect($test_base);

$name = 'PHPT_GEN_ID_' . str_repeat('X', 51);
ibase_query($db, "CREATE SEQUENCE $name");
ibase_commit($db);

var_dump(ibase_gen_id($name, 1, $db));
var_dump(ibase_gen_id($name, 5000000000, $db));
var_dump(ibase_gen_id($name, -5000000000, $db));

ibase_query($db, 'CREATE SEQUENCE "phpt gen id"');
ibase_commit($db);
var_dump(ibase_gen_id('"phpt gen id"', 7, $db));

var_dump(ibase_gen_id(str_repeat('X', 300), 1, $db));
var_dump(ibase_gen_id(str_repeat('X', 600), 1, $db));

ibase_query($db, "DROP SEQUENCE $name");
ibase_query($db, 'DROP SEQUENCE "phpt gen id"');
ibase_commit($db);
ibase_close($db);

?>
--EXPECTF--
int(1)
int(5000000001)
int(1)
int(7)

Warning: ibase_gen_id(): Dynamic SQL Error SQL error code = -104 token size exceeds limit %s
bool(false)

Warning: ibase_gen_id(): Invalid generator name in %s
bool(false)
