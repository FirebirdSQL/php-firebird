--TEST--
ibase_gen_id(): sequence names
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

    $meta_len = get_fb_version() < 40 ? 31 : 63;

    $name_x = str_repeat('X', $meta_len);
    var_dump(ibase_query($db, "CREATE SEQUENCE $name_x"));
    ibase_commit_ret($db);

    $name_y = str_repeat('Y', $meta_len + 1);
    var_dump(ibase_query($db, "CREATE SEQUENCE $name_y"));
    ibase_commit_ret($db);

    $name_q = '"phpt gen id"';
    ibase_query($db, "CREATE SEQUENCE $name_q");
    ibase_commit($db);
    var_dump(ibase_gen_id($name_q, 7, $db));

    var_dump(ibase_gen_id(str_repeat('X', 300), 1, $db));
    var_dump(ibase_gen_id(str_repeat('X', 600), 1, $db));

    ibase_close($db);
})();

?>
--EXPECTF--
bool(true)

Warning: ibase_query(): %sName longer than database column size %s
bool(false)
int(7)

Warning: ibase_gen_id(): Dynamic SQL Error SQL error code = -104 token size exceeds limit %s
bool(false)

Warning: ibase_gen_id(): Invalid generator name %s
bool(false)
