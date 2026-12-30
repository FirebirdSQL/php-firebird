<?php

function out_table($table_name)
{
	echo "--- $table_name ---\n";
	$res = ibase_query("select * from $table_name");
	while ($r = ibase_fetch_row($res)) {
		echo join("\t",$r)."\t\n";
	}
	ibase_free_result($res);
	echo "---\n";
}

function out_result($result, $table_name = "")
{
	echo "--- $table_name ---\n";
	while ($r = ibase_fetch_row($result)) {
		echo join("\t",$r)."\t\n";
	}
	echo "---\n";
}

function out_result_trap_error($result, $table_name = "")
{
   echo "--- $table_name ---\n";
   while ($r = @ibase_fetch_row($result)) {
		echo join("\t",$r)."\t\n";
   }
   echo "errmsg [" . ibase_errmsg() . "]\n";
   echo "---\n";
}

function fields2sql_parts($fields) {
    $fields_str = '"'.join('","', $fields).'"';
    $q_str = join(",", array_fill(0, count($fields), "?"));
    return [$fields_str, $q_str];
}

function array2sql_parts($data) {
    return [...fields2sql_parts(array_keys($data)), $data];
}

function dump_rows($q, int $flags = 0) {
    while($row = ibase_fetch_assoc($q, $flags)){
        var_dump($row);
    }
}

function dump_table_rows($table, $tr = null, int $flags = 0) {
    $args = [];
    if($tr)$args[] = $tr;
    $args[] = sprintf('SELECT * FROM "%s"', $table);

    dump_rows(ibase_query(...$args), $flags);
}

function insert_into($table, $data, $tr = null) {
    $args = [];
    if($tr) $args[] = $tr;
    [$fields_str, $q_str] = array2sql_parts($data);
    $args[] = sprintf('INSERT INTO "%s" (%s) VALUES (%s)',
        $table, $fields_str, $q_str
    );

    return ibase_query(...array_merge($args, array_values($data)));
}

/**
 * Firebird versions below are all on the FB_API_VER scale: 2.5 is 25, 5.0 is 50.
 *
 * A feature needs three things to have it, and there is one family per thing:
 *   fbapi       what the extension was built against  (FB_API_VER)
 *   fbclient    the client library loaded right now   (ibase_get_client_version())
 *   fbserver    the server on the other end           (get_fb_version())
 *   fbeffective the lower of fbapi and fbclient       (IBASE_EFFECTIVE_VER)
 *
 * Normally a test wants skip_if_fbeffective_lt() plus skip_if_fbserver_lt(), because the
 * first two questions are really one. Reach for skip_if_fbapi_lt() only when a test pairs
 * a new binary with an old client on purpose, so the resolved value is low by design.
 */
function skip_if_fbapi_lt(int $v): void {
    if(FB_API_VER < $v)die("skip built against FB_API_VER " . FB_API_VER . " < $v");
}

function skip_if_fbeffective_lt(int $v): void {
    if(IBASE_EFFECTIVE_VER < $v)die("skip effective version " . IBASE_EFFECTIVE_VER
        . " < $v (built against " . FB_API_VER . ", client " . ibase_get_client_version() . ")");
}

function skip_if_fbclient_lt(int $v): void {
    if(!function_exists("ibase_get_client_version"))die("skip Firebird client library version (undefined) < $v");
    if(($cv = ibase_get_client_version()) < $v)die("skip Firebird client library version $cv < $v");
}

function skip_if_fbclient_gte(int $v): void {
    if(function_exists("ibase_get_client_version")) {
        if(($cv = ibase_get_client_version()) >= $v)die("skip Firebird client library version $cv >= $v");
    }
}

function skip_if_fbserver_lt(int $v): void {
    if(($cv = get_fb_version()) < $v)die("skip Firebird server version $cv < $v");
}

function skip_if_fbserver_gt(int $v): void {
    if(($cv = get_fb_version()) > $v)die("skip Firebird server version $cv > $v");
}

function skip_if_fbserver_gte(int $v): void {
    if(($cv = get_fb_version()) >= $v)die("skip Firebird server version $cv >= $v");
}

function skip_if_ext_lt(int $v): void {
    if(!defined('IBASE_VER'))die("Skip IBASE_VER (not defined) < $v");
    if(IBASE_VER < $v)die("Skip IBASE_VER ".IBASE_VER." < $v");
}

function skip_if_ext_gte(int $v): void {
    if(defined('IBASE_VER')) {
        if(IBASE_VER >= $v)die("Skip IBASE_VER ".IBASE_VER." >= $v");
    }
}

function skip_if_php_lt(float $v): void {
    $cv = (float)PHP_MAJOR_VERSION.".".PHP_MINOR_VERSION;
    if($cv < $v)die("skip PHP version $cv < $v");
}

function skip_if_php_gte(float $v): void {
    $cv = (float)PHP_MAJOR_VERSION.".".PHP_MINOR_VERSION;
    if($cv >= $v)die("skip PHP version $cv >= $v");
}

function ibase_query_bulk(array $queries, $tr = null) {
    foreach($queries as $q){
        if(is_array($q)){
            [$sql, $args] = $q;
        } else {
            $sql = $q;
            $args = [];
        }

        if($tr) {
            ibase_query($tr, $sql, ...$args);
        } else {
            ibase_query($sql, ...$args);
        }
    }
}

function php_ibase_exception_handler(Throwable $e) {
   echo "Fatal error: Uncaught ".get_class($e).": ", $e->getMessage(), "\n";
}

/* Sleep in short steps until $calls has $n entries or $timeout seconds pass.
 * Event handlers still run on their own while this sleeps; it only stops early. */
function sleep_n(array &$calls, int $n, float $timeout = 10.0): void {
    $end = microtime(true) + $timeout;
    while (count($calls) < $n && microtime(true) < $end) {
        usleep(10000);
    }
}
