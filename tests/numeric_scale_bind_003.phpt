--TEST--
Binding to scaled NUMERIC: rounding, scaled overflow, bad strings, float precision, INF/NAN
--SKIPIF--
<?php include("skipif.inc"); ?>
--INI--
serialize_precision=-1
--FILE--
<?php

require("interbase.inc");

/** @var string $test_base */
ibase_connect($test_base);

(function() {
    $bind = function(string $type, $v) {
        $q = ibase_query("SELECT CAST(? AS $type) FROM RDB\$DATABASE", $v);
        // A conversion error can surface either at execute or at fetch
        if ($q && ($row = ibase_fetch_row($q))) {
            var_dump($row[0]);
        }
    };

    // Same cases as firebird-php tests/bind_types_001.phpt
    print "--- NUMERIC(9,2)\n";
    foreach (["1.234", "1.235", "-1.235", 5, "5", 5.5, 1234567.89, "1e3", " 12 ", 21474836, 21474837, "abc"] as $v) {
        $bind("NUMERIC(9,2)", $v);
    }

    print "--- NUMERIC(18,9) float precision\n";
    $bind("NUMERIC(18,9)", 1234567.891234567);

    print "--- overflow after scaling\n";
    $bind("NUMERIC(18,2)", PHP_INT_MAX);

    print "--- INF/NAN\n";
    foreach ([INF, -INF, NAN] as $v) {
        $bind("INTEGER", $v);
        $bind("NUMERIC(9,2)", $v);
    }

    print "--- bound variable is not modified\n";
    $v = 5.5;
    ibase_query("SELECT CAST(? AS NUMERIC(9,2)) FROM RDB\$DATABASE", $v);
    var_dump($v);
})();

?>
--EXPECTF--
--- NUMERIC(9,2)
string(4) "1.23"
string(4) "1.24"
string(5) "-1.24"
string(4) "5.00"
string(4) "5.00"
string(4) "5.50"
string(10) "1234567.89"
string(7) "1000.00"
string(5) "12.00"
string(11) "21474836.00"

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 arithmetic exception, numeric overflow, or string truncation numeric value is out of range  in %s on line %d

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 conversion error from string "abc"  in %s on line %d
--- NUMERIC(18,9) float precision
string(17) "1234567.891234567"
--- overflow after scaling

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 arithmetic exception, numeric overflow, or string truncation numeric value is out of range  in %s on line %d
--- INF/NAN

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 conversion error from string "INF"  in %s on line %d

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 conversion error from string "INF"  in %s on line %d

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 conversion error from string "-INF"  in %s on line %d

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 conversion error from string "-INF"  in %s on line %d

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 conversion error from string "NAN"  in %s on line %d

Warning: ibase_fetch_row(): Dynamic SQL Error SQL error code = -303 conversion error from string "NAN"  in %s on line %d
--- bound variable is not modified
float(5.5)
