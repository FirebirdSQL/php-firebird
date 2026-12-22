--TEST--
ibase_blob_open(), ibase_blob_info(), ibase_blob_echo(): empty BLOB ID
--SKIPIF--
<?php include("skipif.inc"); ?>
--FILE--
<?php

require("interbase.inc");

$db = ibase_connect($test_base);

foreach (['', 'nonsense'] as $id) {
    var_dump(@ibase_blob_open($db, $id), ibase_errmsg());
    var_dump(@ibase_blob_info($db, $id), ibase_errmsg());
    var_dump(@ibase_blob_echo($db, $id), ibase_errmsg());
}

ibase_close($db);

?>
--EXPECT--
bool(false)
string(23) "String is not a BLOB ID"
bool(false)
string(20) "Unrecognized BLOB ID"
bool(false)
string(20) "Unrecognized BLOB ID"
bool(false)
string(23) "String is not a BLOB ID"
bool(false)
string(20) "Unrecognized BLOB ID"
bool(false)
string(20) "Unrecognized BLOB ID"
