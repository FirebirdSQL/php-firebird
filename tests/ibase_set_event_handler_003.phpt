--TEST--
ibase_set_event_handler(): handler frees itself; several handlers fire together
--SKIPIF--
<?php
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

function post_events($db, ...$names) {
	$sql = "EXECUTE BLOCK AS BEGIN";
	foreach ($names as $name) {
		$sql .= " POST_EVENT '$name';";
	}
	ibase_query($db, "$sql END");
	ibase_commit($db);
}

$db = ibase_connect($test_base);
$calls = [];

/* a handler that frees its own event is not called again */
$e1 = ibase_set_event_handler($db, function ($name) use (&$calls, &$e1) {
	$calls[] = "1:$name";
	var_dump(ibase_free_event_handler($e1));
	return true;
}, 'EV_A');

/* handlers of different events posted together all run, once each */
$e2 = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = "2:$name";
	return true;
}, 'EV_B');
$e3 = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = "3:$name";
	return true;
}, 'EV_C');

post_events($db, 'EV_A');
sleep_n($calls, 1);
post_events($db, 'EV_A');
usleep(300000); /* the handler freed itself: nothing may come */
post_events($db, 'EV_B', 'EV_C');
sleep_n($calls, 3);

sort($calls);
var_dump($calls);

ibase_free_event_handler($e2);
ibase_free_event_handler($e3);
echo "end\n";
?>
--EXPECT--
bool(true)
array(3) {
  [0]=>
  string(6) "1:EV_A"
  [1]=>
  string(6) "2:EV_B"
  [2]=>
  string(6) "3:EV_C"
}
end
