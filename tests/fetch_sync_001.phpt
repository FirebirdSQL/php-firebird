--TEST--
IBASE_FETCH_SYNC preserves rows, end of cursor and prepared statement reuse
--SKIPIF--
<?php
include("skipif.inc");
skip_if_fbserver_lt(30);
?>
--FILE--
<?php
require("interbase.inc");

$db = ibase_connect($test_base);
$q = ibase_prepare($db, 'select first ? row_number() over () as n,
    cast(\'test\' as varchar(2600)) as s, cast(null as integer) as v
    from rdb$types a cross join rdb$types b');

// With a NONE connection, 240 rows end in the second half of a fetch
// batch on Firebird 5. Check the server trace for isc_req_sync as well.
foreach ([0, 240, 500, 1200] as $limit) {
    $r = ibase_execute($q, $limit);
    $i = 0;
    while (($row = ibase_fetch_row($r, IBASE_FETCH_SYNC)) !== false) {
        if ((int) $row[0] !== ++$i || $row[1] !== 'test' || $row[2] !== null) {
            die("wrong row at $i");
        }
    }
    echo "$i rows\n";
    var_dump(ibase_fetch_row($r, IBASE_FETCH_SYNC));
    ibase_free_result($r);
}

$r = ibase_execute($q, 240);
var_dump(ibase_fetch_assoc($r, IBASE_FETCH_SYNC)['S']);
ibase_free_result($r);
$r = ibase_execute($q, 1);
var_dump(ibase_fetch_object($r, IBASE_FETCH_SYNC)->S);
ibase_free_result($r);
ibase_free_query($q);

// A real error in a batch must follow all the rows before it.
$r = ibase_query($db, 'select cast(100 / (cast(i as integer) - 3) as integer)
    from (select first 5 row_number() over () as i from rdb$types)');
while (($row = @ibase_fetch_row($r, IBASE_FETCH_SYNC)) !== false) {
    echo $row[0], "\n";
}
var_dump(ibase_errcode());
ibase_free_result($r);
?>
--EXPECT--
0 rows
bool(false)
240 rows
bool(false)
500 rows
bool(false)
1200 rows
bool(false)
string(4) "test"
string(4) "test"
-50
-100
int(-802)
