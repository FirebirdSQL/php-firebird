--TEST--
ibase_set_event_handler(): one handler for several events throwing for one of them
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

$e = ibase_set_event_handler($db, function ($name) use (&$calls) {
	$calls[] = $name;
	if ($name != 'EV_B') {
		throw new Exception("from $name");
	}
	return true;
}, 'EV_A', 'EV_B', 'EV_C');

usleep(300000);

/* Handlers run when PHP's VM is interrupted: after a call returns or at a loop's jump.
 * While events may arrive, have neither outside the try blocks; the catches only store. */
$exceptions = [];
try {
	ibase_query($db, "EXECUTE BLOCK AS BEGIN POST_EVENT 'EV_A'; POST_EVENT 'EV_B'; POST_EVENT 'EV_C'; END");
	ibase_commit($db);
	usleep(300000);
} catch (Exception $ex) {
	$exceptions[] = $ex;
}
try {
	usleep(300000);
} catch (Exception $ex) {
	$exceptions[] = $ex;
}
foreach ($exceptions as $ex) {
	for (; $ex; $ex = $ex->getPrevious()) {
		$caught[] = $ex->getMessage();
	}
}

/* the handler ran for every event, and both exceptions came through */
sort($calls);
var_dump($calls);
sort($caught);
var_dump($caught);

ibase_free_event_handler($e);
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
