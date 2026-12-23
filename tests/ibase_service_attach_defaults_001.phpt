--TEST--
ibase_service_attach(): falls back to ibase.default_user and ibase.default_password
--SKIPIF--
<?php include("skipif.inc"); ?>
--FILE--
<?php

require("interbase.inc");

[$server] = strpos($test_base, ':') > 1 ? explode(':', $test_base, 2) : ['localhost'];
$saved = [ini_get('ibase.default_user'), ini_get('ibase.default_password')];

/* the defaults are used when no user name or password is given */
ini_set('ibase.default_user', $user);
ini_set('ibase.default_password', 'not-the-password');
var_dump(@ibase_service_attach($server));

ini_set('ibase.default_password', $password);
$svc = ibase_service_attach($server);
var_dump(is_resource($svc));
var_dump(is_string(ibase_server_info($svc, IBASE_SVC_SERVER_VERSION)));
ibase_service_detach($svc);

/* arguments still win over the defaults */
ini_set('ibase.default_password', 'not-the-password');
$svc = ibase_service_attach($server, $user, $password);
var_dump(is_resource($svc));
ibase_service_detach($svc);

ini_set('ibase.default_user', $saved[0]);
ini_set('ibase.default_password', $saved[1]);

?>
--EXPECT--
bool(false)
bool(true)
bool(true)
bool(true)
