--TEST--
ibase_set_event_handler(): a handler throwing does not hold back the other events
--SKIPIF--
<?php
if (PHP_OS == "WINNT") echo "skip";
include("skipif.inc");
?>
--FILE--
<?php

require("interbase.inc");

$db = ibase_connect($test_base);
$calls = $caught = [];

$e1 = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = $name;
	throw new Exception("from $name");
}, 'EV_A');
$e2 = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = $name;
	return true;
}, 'EV_B');
$e3 = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = $name;
	throw new Exception("from $name");
}, 'EV_C');

usleep(300000);

/* Handlers run when PHP's VM is interrupted: after a call returns or at a loop's jump.
 * While events may arrive, have neither outside the try blocks; the catches only store. */
$exceptions = [];
try {
	ibase_query($db, "EXECUTE BLOCK AS BEGIN POST_EVENT 'EV_A'; POST_EVENT 'EV_B'; POST_EVENT 'EV_C'; END");
	ibase_commit($db);
	usleep(300000);
} catch (Exception $e) {
	$exceptions[] = $e;
}
try {
	usleep(300000);
} catch (Exception $e) {
	$exceptions[] = $e;
}
foreach ($exceptions as $e) {
	for (; $e; $e = $e->getPrevious()) {
		$caught[] = $e->getMessage();
	}
}

/* every handler ran, and both exceptions came through (chained if they came together) */
sort($calls);
var_dump($calls);
sort($caught);
var_dump($caught);

ibase_free_event_handler($e1);
ibase_free_event_handler($e2);
ibase_free_event_handler($e3);
echo "end\n";
?>
--EXPECT--
array(3) {
  [0]=>
  string(4) "EV_A"
  [1]=>
  string(4) "EV_B"
  [2]=>
  string(4) "EV_C"
}
array(2) {
  [0]=>
  string(9) "from EV_A"
  [1]=>
  string(9) "from EV_C"
}
end
