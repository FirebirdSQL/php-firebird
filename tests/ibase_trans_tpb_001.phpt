--TEST--
ibase_trans(): the longest transaction parameter buffer (read committed, record version, wait, lock timeout)
--SKIPIF--
<?php include("skipif.inc"); ?>
--FILE--
<?php

require("interbase.inc");

$flags = IBASE_WRITE | IBASE_COMMITTED | IBASE_REC_VERSION | IBASE_WAIT | IBASE_LOCK_TIMEOUT;
$sql = 'select mon$isolation_mode, mon$read_only, mon$lock_timeout from mon$transactions
    where mon$transaction_id = current_transaction';

$db1 = ibase_connect($test_base);
$db2 = ibase_connect($test_base, $user, $password, 'UTF8');

// one link
$tr = ibase_trans($flags, 3, $db1);
var_dump(ibase_fetch_row(ibase_query($db1, $tr, $sql))[2]);
ibase_commit($tr);

// two links, each with its own lock timeout: each must keep its own buffer
$tr = ibase_trans($flags, 3, $db1, $flags, 300, $db2);
var_dump(ibase_fetch_row(ibase_query($db1, $tr, $sql))[2]);
var_dump(ibase_fetch_row(ibase_query($db2, $tr, $sql))[2]);
ibase_commit($tr);

ibase_close($db1);
ibase_close($db2);

?>
--EXPECT--
int(3)
int(3)
int(300)
