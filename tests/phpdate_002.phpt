--TEST--
Zone-less DATE, TIME and TIMESTAMP are bound and read in UTC, whatever PHP's default zone is
--SKIPIF--
<?php include("skipif.inc"); ?>
--FILE--
<?php

require("interbase.inc");

/** @var string $test_base */
ibase_connect($test_base);

(function() {
    date_default_timezone_set('Europe/Riga');

    ibase_query("CREATE TABLE TTEST (N INTEGER, D DATE, T TIME, TS TIMESTAMP)");
    ibase_commit();

    ibase_query("INSERT INTO TTEST VALUES (1, DATE '2025-01-15', TIME '12:00:00', TIMESTAMP '2025-07-15 12:00:00')");
    ibase_query("INSERT INTO TTEST VALUES (2, DATE '1900-03-01', TIME '23:59:59.1234', TIMESTAMP '2500-12-31 23:59:59.9999')");
    // 03:30 does not exist in Riga that night: clocks go from 03:00 to 04:00
    ibase_query("INSERT INTO TTEST VALUES (3, ?, ?, ?)", '2026-03-29', '03:30:00', '2026-03-29 03:30:00');
    ibase_commit();

    $q = ibase_query("SELECT D, T, TS FROM TTEST ORDER BY N");
    while ($row = ibase_fetch_row($q, IBASE_PHPDATE)) {
        echo $row[0]->format('Y-m-d T U'), " | ", $row[1]->format('H:i:s.u T'), " | ", $row[2]->format('Y-m-d H:i:s.u T U'), "\n";
    }
})();

?>
--EXPECT--
2025-01-15 UTC 1736899200 | 12:00:00.000000 UTC | 2025-07-15 12:00:00.000000 UTC 1752580800
1900-03-01 UTC -2203891200 | 23:59:59.123400 UTC | 2500-12-31 23:59:59.999900 UTC 16756761599
2026-03-29 UTC 1774742400 | 03:30:00.000000 UTC | 2026-03-29 03:30:00.000000 UTC 1774755000
