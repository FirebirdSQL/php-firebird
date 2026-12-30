--TEST--
ibase_gen_id(): UTF8 sequence names
--SKIPIF--
<?php
include("skipif.inc");
if (get_fb_version() < 40) die("skip needs Firebird 4.0 or later");
?>
--FILE--
<?php

require("interbase.inc");

(function(){
    global $test_base;

    $db = ibase_connect($test_base);

    $meta_len = get_fb_version() < 40 ? 31 : 63;

    $name_utf1 = sprintf('"%s"', str_repeat('😁', $meta_len));
    var_dump(ibase_query($db, "CREATE SEQUENCE $name_utf1"));
    ibase_commit_ret($db);

    $name_utf2 = sprintf('"%s"', str_repeat('😲', $meta_len + 1));
    var_dump(ibase_query($db, "CREATE SEQUENCE $name_utf2"));
    ibase_commit_ret($db);

    var_dump(ibase_gen_id($name_utf1, 1, $db));
    var_dump(ibase_gen_id($name_utf2, 1, $db));

    ibase_close($db);
})();

?>
--EXPECTF--
bool(true)

Warning: ibase_query(): Dynamic SQL Error SQL error code = -104 token size exceeds limit %s
bool(false)
int(1)

Warning: ibase_gen_id(): Dynamic SQL Error SQL error code = -104 token size exceeds limit %s
bool(false)
