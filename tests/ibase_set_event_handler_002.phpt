--TEST--
ibase_set_event_handler(): handler runs for each event posted together
--SKIPIF--
<?php
if (PHP_OS == "WINNT") echo "skip";
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

$db = ibase_connect($test_base);

ibase_query($db, "CREATE PROCEDURE p_ev_002 AS BEGIN POST_EVENT 'EV_A'; POST_EVENT 'EV_B'; END");
ibase_commit($db);

$calls = [];
$e = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = $name;
	return true;
}, 'EV_A', 'EV_B');

usleep(300000);
ibase_query($db, "EXECUTE PROCEDURE p_ev_002");
ibase_commit($db);
for ($t = 0; $t < 30; ++$t) {
	usleep(10000);
}

sort($calls);
var_dump($calls);

ibase_free_event_handler($e);
ibase_query($db, "DROP PROCEDURE p_ev_002");
ibase_commit($db);
echo "end\n";
?>
--EXPECT--
array(2) {
  [0]=>
  string(4) "EV_A"
  [1]=>
  string(4) "EV_B"
}
end
