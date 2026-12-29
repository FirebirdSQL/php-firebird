--TEST--
ibase_set_event_handler(): a handler is not interrupted by other handlers
--SKIPIF--
<?php
if (PHP_OS == "WINNT") echo "skip";
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

function wait_events() {
	for ($t = 0; $t < 30; ++$t) {
		usleep(10000);
	}
}

$db = ibase_connect($test_base);
$calls = [];

/* EV_A's handler posts EV_B and waits for it to arrive: EV_B's handler runs after */
$e1 = ibase_set_event_handler($db, function ($name) use (&$calls, $db) {
	$calls[] = "$name start";
	ibase_query($db, "EXECUTE BLOCK AS BEGIN POST_EVENT 'EV_B'; END");
	ibase_commit($db);
	wait_events();
	$calls[] = "$name end";
	return true;
}, 'EV_A');
$e2 = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = $name;
	return true;
}, 'EV_B');

usleep(300000);
ibase_query($db, "EXECUTE BLOCK AS BEGIN POST_EVENT 'EV_A'; END");
ibase_commit($db);
wait_events();
wait_events();

var_dump($calls);

ibase_free_event_handler($e1);
ibase_free_event_handler($e2);
echo "end\n";
?>
--EXPECT--
array(3) {
  [0]=>
  string(10) "EV_A start"
  [1]=>
  string(8) "EV_A end"
  [2]=>
  string(4) "EV_B"
}
end
