/*
   +----------------------------------------------------------------------+
   | PHP Version 7, 8                                                     |
   +----------------------------------------------------------------------+
   | Copyright (c) The PHP Group                                          |
   +----------------------------------------------------------------------+
   | This source file is subject to version 3.01 of the PHP license,      |
   | that is bundled with this package in the file LICENSE, and is        |
   | available through the world-wide-web at the following url:           |
   | http://www.php.net/license/3_01.txt                                  |
   | If you did not receive a copy of the PHP license and are unable to   |
   | obtain it through the world-wide-web, please send a note to          |
   | license@php.net so we can mail you a copy immediately.               |
   +----------------------------------------------------------------------+
   | Authors: Jouni Ahto <jouni.ahto@exdec.fi>                            |
   |          Andrew Avdeev <andy@simgts.mv.ru>                           |
   |          Ard Biesheuvel <a.k.biesheuvel@its.tudelft.nl>              |
   |          Martin Koeditz <martin.koeditz@it-syn.de>                   |
   |          others                                                      |
   +----------------------------------------------------------------------+
   | You'll find history on Github                                        |
   | https://github.com/FirebirdSQL/php-firebird/commits/master           |
   +----------------------------------------------------------------------+
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"

#if HAVE_IBASE

#include "php_interbase.h"
#include "php_ibase_includes.h"
#include "zend_smart_str.h"

typedef struct {
	isc_svc_handle handle;
	char *hostname;
	char *username;
	zend_resource *res;
} ibase_service;

static int le_service;

static void _php_ibase_free_service(zend_resource *rsrc) /* {{{ */
{
	ibase_service *sv = (ibase_service *) rsrc->ptr;

	if (isc_service_detach(IB_STATUS, &sv->handle)) {
		_php_ibase_error();
	}

	if (sv->hostname) {
		efree(sv->hostname);
	}
	if (sv->username) {
		efree(sv->username);
	}

	efree(sv);
}
/* }}} */

/* the svc api seems to get confused after an error has occurred,
   so invalidate the handle on errors */
#define IBASE_SVC_ERROR(svm) \
	do { zend_list_delete(svm->res); _php_ibase_error(); } while (0)


void php_ibase_service_minit(INIT_FUNC_ARGS) /* {{{ */
{
	le_service = zend_register_list_destructors_ex(_php_ibase_free_service, NULL,
		LE_SCVH, module_number);
}
/* }}} */

/* Append a string item with a 2-byte length to a service parameter block */
static bool _php_ibase_spb_str(smart_str *spb, char tag, const char *s, size_t len) /* {{{ */
{
	if (len > 0xFFFF) {
		_php_ibase_module_error("Internal error: SPB item too long (%zd)", len);
		return false;
	}
	smart_str_appendc(spb, tag);
	smart_str_appendc(spb, (char)len);
	smart_str_appendc(spb, (char)(len >> 8));
	smart_str_appendl(spb, s, len);
	return true;
}
/* }}} */

/* Append a 4-byte integer item to a service parameter block */
static void _php_ibase_spb_int(smart_str *spb, char tag, zend_long value) /* {{{ */
{
	smart_str_appendc(spb, tag);
	smart_str_appendc(spb, (char)value);
	smart_str_appendc(spb, (char)(value >> 8));
	smart_str_appendc(spb, (char)(value >> 16));
	smart_str_appendc(spb, (char)(value >> 24));
}
/* }}} */

/* Start a service action; frees the parameter block */
static bool _php_ibase_spb_start(ibase_service *svm, smart_str *spb) /* {{{ */
{
	bool ok;

	if (ZSTR_LEN(spb->s) > 0xFFFF) {
		_php_ibase_module_error("Internal error: SPB too long (%zd)", ZSTR_LEN(spb->s));
		smart_str_free(spb);
		return false;
	}
	ok = !isc_service_start(IB_STATUS, &svm->handle, NULL,
		(unsigned short)ZSTR_LEN(spb->s), ZSTR_VAL(spb->s));
	smart_str_free(spb);
	if (!ok) {
		IBASE_SVC_ERROR(svm);
	}
	return ok;
}
/* }}} */

static void _php_ibase_user(INTERNAL_FUNCTION_PARAMETERS, char operation) /* {{{ */
{
	/* user = 0, password = 1, first_name = 2, middle_name = 3, last_name = 4 */
	static char const user_flags[] = { isc_spb_sec_username, isc_spb_sec_password,
	    isc_spb_sec_firstname, isc_spb_sec_middlename, isc_spb_sec_lastname };
	char *args[] = { NULL, NULL, NULL, NULL, NULL };
	size_t args_len[] = { 0, 0, 0, 0, 0 };
	int i;
	smart_str spb = {0};
	zval *res;
	ibase_service *svm;

	RESET_ERRMSG;

	if (FAILURE == zend_parse_parameters(ZEND_NUM_ARGS(),
			(operation == isc_action_svc_delete_user) ? "rs" : "rss|s!s!s!",
			&res, &args[0], &args_len[0], &args[1], &args_len[1], &args[2], &args_len[2],
			&args[3], &args_len[3], &args[4], &args_len[4])) {
		RETURN_FALSE;
	}

	svm = (ibase_service *)zend_fetch_resource_ex(res, "Interbase service manager handle",
		le_service);

	if (!svm) {
		RETURN_FALSE;
	}

	smart_str_appendc(&spb, operation);

	for (i = 0; i < sizeof(user_flags); ++i) {
		if (args[i] != NULL && !_php_ibase_spb_str(&spb, user_flags[i], args[i], args_len[i])) {
			smart_str_free(&spb);
			RETURN_FALSE;
		}
	}

	/* now start the job */
	RETURN_BOOL(_php_ibase_spb_start(svm, &spb));
}
/* }}} */

/* {{{ proto bool ibase_add_user(resource service_handle, string user_name, string password [, string first_name [, string middle_name [, string last_name]]])
   Add a user to security database */
PHP_FUNCTION(ibase_add_user)
{
	_php_ibase_user(INTERNAL_FUNCTION_PARAM_PASSTHRU, isc_action_svc_add_user);
}
/* }}} */

/* {{{ proto bool ibase_modify_user(resource service_handle, string user_name, string password [, string first_name [, string middle_name [, string last_name]]])
   Modify a user in security database */
PHP_FUNCTION(ibase_modify_user)
{
	_php_ibase_user(INTERNAL_FUNCTION_PARAM_PASSTHRU, isc_action_svc_modify_user);
}
/* }}} */

/* {{{ proto bool ibase_delete_user(resource service_handle, string user_name, string password [, string first_name [, string middle_name [, string last_name]]])
   Delete a user from security database */
PHP_FUNCTION(ibase_delete_user)
{
	_php_ibase_user(INTERNAL_FUNCTION_PARAM_PASSTHRU, isc_action_svc_delete_user);
}
/* }}} */

/* {{{ proto resource ibase_service_attach([string host [, string dba_username [, string dba_password]]])
   Connect to the service manager */
PHP_FUNCTION(ibase_service_attach)
{
	size_t hlen = 0, ulen = 0, plen = 0;
	ibase_service *svm;
	char *host = NULL, *user = NULL, *pass = NULL, *c;
	char buf[350];
	char loc[128] = "service_mgr";
	isc_svc_handle handle = 0;
	unsigned short p = 0;

	RESET_ERRMSG;

	if (SUCCESS != zend_parse_parameters(ZEND_NUM_ARGS(), "|s!s!s!",
			&host, &hlen, &user, &ulen, &pass, &plen)) {

		RETURN_FALSE;
	}

	/* like ibase_connect(), fall back to the defaults in php.ini */
	if (!ulen && (c = INI_STR("ibase.default_user"))) {
		user = c;
		ulen = strlen(c);
	}
	if (!plen && (c = INI_STR("ibase.default_password"))) {
		pass = c;
		plen = strlen(c);
	}

	if (ulen > 63) {
		_php_ibase_module_error("Internal error: dba_username too long");
		RETURN_FALSE;
	}

	if (plen > 255) {
		_php_ibase_module_error("Internal error: dba_password too long");
		RETURN_FALSE;
	}

	// 13 = strlen(":service_mgr") + \0;
	if (hlen + 13 > sizeof(loc)) {
		_php_ibase_module_error("Internal error: insufficient buffer space for name of the service (%zd)", hlen + 13);
		RETURN_FALSE;
	}

	buf[p++] = isc_spb_version;
	buf[p++] = isc_spb_current_version;

	if(ulen > 0){
		buf[p++] = isc_spb_user_name;
		buf[p++] = (char)ulen;
		memcpy(&buf[p], user, ulen);
		p += (unsigned short)ulen;
	}

	if(plen > 0){
		buf[p++] = isc_spb_password;
		buf[p++] = (char)plen;
		memcpy(&buf[p], pass, plen);
		p += (unsigned short)plen;
	}

	if(hlen > 0){
		slprintf(loc, sizeof(loc), "%s:service_mgr", host);
	}

	/* attach to the service manager */
	if (isc_service_attach(IB_STATUS, 0, loc, &handle, p, buf)) {
		_php_ibase_error();
		RETURN_FALSE;
	}

	svm = (ibase_service*)emalloc(sizeof(ibase_service));
	svm->handle = handle;
	svm->hostname = hlen > 0 ? estrdup(host) : NULL;
	svm->username = ulen > 0 ? estrdup(user) : NULL;

	RETVAL_RES(zend_register_resource(svm, le_service));
	Z_TRY_ADDREF_P(return_value);
	svm->res = Z_RES_P(return_value);
}
/* }}} */

/* {{{ proto bool ibase_service_detach(resource service_handle)
   Disconnect from the service manager */
PHP_FUNCTION(ibase_service_detach)
{
	zval *res;

	RESET_ERRMSG;

	if (SUCCESS != zend_parse_parameters(ZEND_NUM_ARGS(), "r", &res)) {
		RETURN_FALSE;
	}

	zend_list_delete(Z_RES_P(res));

	RETURN_TRUE;
}
/* }}} */

static void _php_ibase_service_query(INTERNAL_FUNCTION_PARAMETERS, /* {{{ */
	ibase_service *svm, char info_action)
{
	static char spb[] = { isc_info_svc_timeout, 10, 0, 0, 0 };

	char res_buf[400], *result, *heap_buf = NULL, *heap_p;
	zend_long heap_buf_size = 200, line_len;

	/* info about users requires an action first */
	if (info_action == isc_info_svc_get_users) {
		static char action[] = { isc_action_svc_display_user };

		if (isc_service_start(IB_STATUS, &svm->handle, NULL, sizeof(action), action)) {
			IBASE_SVC_ERROR(svm);
			RETURN_FALSE;
		}
	}

query_loop:
	result = res_buf;

	if (isc_service_query(IB_STATUS, &svm->handle, NULL, sizeof(spb), spb,
			1, &info_action, sizeof(res_buf), res_buf)) {

		IBASE_SVC_ERROR(svm);
		RETURN_FALSE;
	}
	while (*result != isc_info_end) {
		switch (*result++) {
			default:
				RETURN_FALSE;

			case isc_info_svc_line:
				if (! (line_len = isc_vax_integer(result, 2))) {
					/* done */
					if (heap_buf) {
						RETVAL_STRING(heap_buf);
						efree(heap_buf);
						return;
					} else {
						RETURN_TRUE;
					}
				}
				if (!heap_buf || (heap_p - heap_buf + line_len +2) > heap_buf_size) {
					zend_long res_size = heap_buf ? heap_p - heap_buf : 0;

					while (heap_buf_size < (res_size + line_len +2)) {
						heap_buf_size *= 2;
					}
					heap_buf = (char*) erealloc(heap_buf, heap_buf_size);
					heap_p = heap_buf + res_size;
				}
				result += 2;
				*(result+line_len) = 0;
				snprintf(heap_p, heap_buf_size - (heap_p - heap_buf), "%s\n", result);
				heap_p += line_len +1;
				goto query_loop; /* repeat until result is exhausted */

			case isc_info_svc_server_version:
			case isc_info_svc_implementation:
			case isc_info_svc_get_env:
			case isc_info_svc_get_env_lock:
			case isc_info_svc_get_env_msg:
			case isc_info_svc_user_dbpath:
				RETURN_STRINGL(result + 2, isc_vax_integer(result, 2));

			case isc_info_svc_svr_db_info:
				array_init(return_value);

				do {
					switch (*result++) {
						int len;

						case isc_spb_num_att:
							add_assoc_long(return_value, "attachments", isc_vax_integer(result,4));
							result += 4;
							break;

						case isc_spb_num_db:
							add_assoc_long(return_value, "databases", isc_vax_integer(result,4));
							result += 4;
							break;

						case isc_spb_dbname:
							len = isc_vax_integer(result,2);
							add_next_index_stringl(return_value, result +2, len);
							result += len+2;
					}
				} while (*result != isc_info_flag_end);
				return;

			case isc_info_svc_get_users: {
				zval user;
				array_init(return_value);

				while (*result != isc_info_end) {

					switch (*result++) {
						int len;

						case isc_spb_sec_username:
							/* it appears that the username is always first */
							array_init(&user);
							add_next_index_zval(return_value, &user);

							len = isc_vax_integer(result,2);
							add_assoc_stringl(&user, "user_name", result +2, len);
							result += len+2;
							break;

						case isc_spb_sec_firstname:
							len = isc_vax_integer(result,2);
							add_assoc_stringl(&user, "first_name", result +2, len);
							result += len+2;
							break;

						case isc_spb_sec_middlename:
							len = isc_vax_integer(result,2);
							add_assoc_stringl(&user, "middle_name", result +2, len);
							result += len+2;
							break;

						case isc_spb_sec_lastname:
							len = isc_vax_integer(result,2);
							add_assoc_stringl(&user, "last_name", result +2, len);
							result += len+2;
							break;

						case isc_spb_sec_userid:
							add_assoc_long(&user, "user_id", isc_vax_integer(result, 4));
							result += 4;
							break;

						case isc_spb_sec_groupid:
							add_assoc_long(&user, "group_id", isc_vax_integer(result, 4));
							result += 4;
							break;
					}
				}
				return;
			}
		}
	}
}
/* }}} */

static void _php_ibase_backup_restore(INTERNAL_FUNCTION_PARAMETERS, char operation) /* {{{ */
{
	/**
	 * The service wants the database in isc_spb_dbname and the backup file in
	 * isc_spb_bkp_file, for a backup and a restore alike. ibase_backup() takes the
	 * database first and the backup file second. ibase_restore() is documented with
	 * the backup file first, but used to send its first argument as the database,
	 * so working code passes the database first: that stays the default, as
	 * IBASE_LEGACY_RESTORE_ARGS in ibase.legacy_flags.
	 */
	zval *res;
	char *db, *bk, *src, *dst;
	size_t dblen, bklen, srclen, dstlen;
	smart_str spb = {0};
	zend_long opts = 0;
	zend_bool verbose = 0;
	ibase_service *svm;

	RESET_ERRMSG;

	if (SUCCESS != zend_parse_parameters(ZEND_NUM_ARGS(), "rss|lb",
			&res, &src, &srclen, &dst, &dstlen, &opts, &verbose)) {
		RETURN_FALSE;
	}

	if (operation == isc_action_svc_restore && !(IBG(legacy_flags) & PHP_IBASE_LEGACY_RESTORE_ARGS)) {
		bk = src; bklen = srclen;
		db = dst; dblen = dstlen;
	} else {
		db = src; dblen = srclen;
		bk = dst; bklen = dstlen;
	}

	svm = (ibase_service *)zend_fetch_resource_ex(res,
		"Interbase service manager handle", le_service);

	if (!svm) {
		RETURN_FALSE;
	}

	/* fill the param buffer */
	smart_str_appendc(&spb, operation);
	if (!_php_ibase_spb_str(&spb, isc_spb_dbname, db, dblen)
			|| !_php_ibase_spb_str(&spb, isc_spb_bkp_file, bk, bklen)) {
		smart_str_free(&spb);
		RETURN_FALSE;
	}
	_php_ibase_spb_int(&spb, isc_spb_options, opts);

	if (verbose) {
		smart_str_appendc(&spb, isc_spb_verbose);
	}

	/* now start the backup/restore job */
	if (!_php_ibase_spb_start(svm, &spb)) {
		RETURN_FALSE;
	}

	if (!verbose) {
		RETURN_TRUE;
	} else {
		_php_ibase_service_query(INTERNAL_FUNCTION_PARAM_PASSTHRU, svm, isc_info_svc_line);
	}
}
/* }}} */

/* {{{ proto mixed ibase_backup(resource service_handle, string source_db, string dest_file [, int options [, bool verbose]])
   Initiates a backup task in the service manager and returns immediately */
PHP_FUNCTION(ibase_backup)
{
	_php_ibase_backup_restore(INTERNAL_FUNCTION_PARAM_PASSTHRU, isc_action_svc_backup);
}
/* }}} */

/* {{{ proto mixed ibase_restore(resource service_handle, string source_file, string dest_db [, int options [, bool verbose]])
   Initiates a restore task in the service manager and returns immediately */
PHP_FUNCTION(ibase_restore)
{
	_php_ibase_backup_restore(INTERNAL_FUNCTION_PARAM_PASSTHRU, isc_action_svc_restore);
}
/* }}} */

static void _php_ibase_service_action(INTERNAL_FUNCTION_PARAMETERS, char svc_action) /* {{{ */
{
	zval *res;
	char *db;
	size_t dblen;
	smart_str spb = {0};
	zend_long action, argument = 0;
	ibase_service *svm;

	RESET_ERRMSG;

	if (SUCCESS != zend_parse_parameters(ZEND_NUM_ARGS(), "rsl|l",
			&res, &db, &dblen, &action, &argument)) {
		RETURN_FALSE;
	}

	svm = (ibase_service *)zend_fetch_resource_ex(res,
		"Interbase service manager handle", le_service);

	if (!svm) {
		RETURN_FALSE;
	}

	if (svc_action == isc_action_svc_db_stats) {
		switch (action) {
			default:
				goto unknown_option;

			case isc_spb_sts_data_pages:
			case isc_spb_sts_db_log:
			case isc_spb_sts_hdr_pages:
			case isc_spb_sts_idx_pages:
			case isc_spb_sts_sys_relations:
				goto options_argument;
		}
	} else {
		/* these actions all expect different types of arguments */
		switch (action) {
			default:
unknown_option:
				_php_ibase_module_error("Unrecognised option (" ZEND_LONG_FMT ")", action);
				RETURN_FALSE;

			case isc_spb_rpr_check_db:
			case isc_spb_rpr_ignore_checksum:
			case isc_spb_rpr_kill_shadows:
			case isc_spb_rpr_mend_db:
			case isc_spb_rpr_validate_db:
			case isc_spb_rpr_sweep_db:
				svc_action = isc_action_svc_repair;

			case isc_spb_prp_activate:
			case isc_spb_prp_db_online:
options_argument:
				argument |= action;
				action = isc_spb_options;

			case isc_spb_prp_page_buffers:
			case isc_spb_prp_sweep_interval:
			case isc_spb_prp_shutdown_db:
			case isc_spb_prp_deny_new_transactions:
			case isc_spb_prp_deny_new_attachments:
			case isc_spb_prp_set_sql_dialect:
				smart_str_appendc(&spb, svc_action);
				if (!_php_ibase_spb_str(&spb, isc_spb_dbname, db, dblen)) {
					smart_str_free(&spb);
					RETURN_FALSE;
				}
				_php_ibase_spb_int(&spb, (char)action, argument);
				break;

			case isc_spb_prp_reserve_space:
			case isc_spb_prp_write_mode:
			case isc_spb_prp_access_mode:
				smart_str_appendc(&spb, isc_action_svc_properties);
				if (!_php_ibase_spb_str(&spb, isc_spb_dbname, db, dblen)) {
					smart_str_free(&spb);
					RETURN_FALSE;
				}
				smart_str_appendc(&spb, (char)action);
				smart_str_appendc(&spb, (char)argument);
		}
	}

	if (!_php_ibase_spb_start(svm, &spb)) {
		RETURN_FALSE;
	}

	if (svc_action == isc_action_svc_db_stats) {
		_php_ibase_service_query(INTERNAL_FUNCTION_PARAM_PASSTHRU, svm, isc_info_svc_line);
	} else {
		RETURN_TRUE;
	}
}
/* }}} */

/* {{{ proto bool ibase_maintain_db(resource service_handle, string db, int action [, int argument])
   Execute a maintenance command on the database server */
PHP_FUNCTION(ibase_maintain_db)
{
	_php_ibase_service_action(INTERNAL_FUNCTION_PARAM_PASSTHRU, isc_action_svc_properties);
}
/* }}} */

/* {{{ proto string ibase_db_info(resource service_handle, string db, int action [, int argument])
   Request statistics about a database */
PHP_FUNCTION(ibase_db_info)
{
	_php_ibase_service_action(INTERNAL_FUNCTION_PARAM_PASSTHRU, isc_action_svc_db_stats);
}
/* }}} */

/* {{{ proto string ibase_server_info(resource service_handle, int action)
   Request information about a database server */
PHP_FUNCTION(ibase_server_info)
{
	zval *res;
	zend_long action;
	ibase_service *svm;

	RESET_ERRMSG;

	if (SUCCESS != zend_parse_parameters(ZEND_NUM_ARGS(), "rl", &res, &action)) {
		RETURN_FALSE;
	}

	svm = (ibase_service *)zend_fetch_resource_ex(res,
		"Interbase service manager handle", le_service);

	if (!svm) {
		RETURN_FALSE;
	}

	_php_ibase_service_query(INTERNAL_FUNCTION_PARAM_PASSTHRU, svm, (char)action);
}
/* }}} */

#else

void php_ibase_register_service_constants(INIT_FUNC_ARGS) { /* nop */ }

#endif /* HAVE_IBASE */
