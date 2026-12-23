--TEST--
ibase.default_trans_params: the longest transaction parameter buffer for the default transaction
--SKIPIF--
<?php include("skipif.inc"); ?>
--INI--
ibase.default_trans_params=713
ibase.default_lock_timeout=3
--FILE--
<?php

require("interbase.inc");

// IBASE_WRITE | IBASE_COMMITTED | IBASE_REC_VERSION | IBASE_WAIT | IBASE_LOCK_TIMEOUT
var_dump(713 === (IBASE_WRITE | IBASE_COMMITTED | IBASE_REC_VERSION | IBASE_WAIT | IBASE_LOCK_TIMEOUT));

$db = ibase_connect($test_base);
var_dump(ibase_fetch_row(ibase_query($db, 'select mon$lock_timeout from mon$transactions
    where mon$transaction_id = current_transaction')));
ibase_close($db);

?>
--EXPECT--
bool(true)
array(1) {
  [0]=>
  int(3)
}
