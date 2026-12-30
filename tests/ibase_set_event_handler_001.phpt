--TEST--
ibase_set_event_handler(): handlers run on PHP's thread
--SKIPIF--
<?php
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

$db = ibase_connect($test_base);

ibase_query($db, "CREATE PROCEDURE p_ev_001 AS BEGIN POST_EVENT 'EV_A'; END");
ibase_commit($db);

$calls = [];
$e = ibase_set_event_handler($db, function ($name, $link) use (&$calls, $db) {
	$calls[] = [$name, $link === $db, str_repeat('x', 3)];
	return count($calls) < 3; /* stop after the third event */
}, 'EV_A');
var_dump(is_resource($e));

for ($i = 1; $i <= 3; ++$i) {
	ibase_query($db, "EXECUTE PROCEDURE p_ev_001");
	ibase_commit($db);
	sleep_n($calls, $i);
}
/* the handler returned false: nothing may come */
for ($i = 0; $i < 3; ++$i) {
	ibase_query($db, "EXECUTE PROCEDURE p_ev_001");
	ibase_commit($db);
}
usleep(300000);

var_dump(count($calls));
var_dump($calls[0]);

ibase_query($db, "DROP PROCEDURE p_ev_001");
ibase_commit($db);
echo "end\n";
?>
--EXPECT--
bool(true)
int(3)
array(3) {
  [0]=>
  string(4) "EV_A"
  [1]=>
  bool(true)
  [2]=>
  string(3) "xxx"
}
end
