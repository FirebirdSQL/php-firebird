--TEST--
Binding floats to scaled NUMERIC with serialize_precision=17
--SKIPIF--
<?php include("skipif.inc"); ?>
--INI--
serialize_precision=17
--FILE--
<?php

require("interbase.inc");

/** @var string $test_base */
ibase_connect($test_base);

(function() {
    $bind = function(string $type, $v) {
        $q = ibase_query("SELECT CAST(? AS $type) FROM RDB\$DATABASE", $v);
        if ($q && ($row = ibase_fetch_row($q))) {
            var_dump($row[0]);
        }
    };

    // 4901.01 has no exact binary form; at 17 digits it is "4901.0100000000002"
    print "--- NUMERIC(9,2)\n";
    foreach ([4901.01, 0.1 + 0.2, 1.005, 4901.015, -0.001, 1234567.89] as $v) {
        $bind("NUMERIC(9,2)", $v);
    }

    print "--- NUMERIC(18,9)\n";
    $bind("NUMERIC(18,9)", 1234567.891234567);

    print "--- INTEGER\n";
    $bind("INTEGER", 5.5);

    print "--- overflow is still reported\n";
    $bind("NUMERIC(9,2)", 1e20);
})();

?>
--EXPECTF--
--- NUMERIC(9,2)
string(7) "4901.01"
string(4) "0.30"
string(4) "1.01"
string(7) "4901.02"
string(4) "0.00"
string(10) "1234567.89"
--- NUMERIC(18,9)
string(17) "1234567.891234567"
--- INTEGER
int(6)
--- overflow is still reported

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 arithmetic exception, numeric overflow, or string truncation numeric value is out of range  in %s on line %d
