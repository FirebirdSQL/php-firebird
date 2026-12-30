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

#ifndef PHP_IBASE_INCLUDES_H
#define PHP_IBASE_INCLUDES_H

#include "php.h"
#include <ibase.h>

#ifndef SQLDA_CURRENT_VERSION
#define SQLDA_CURRENT_VERSION SQLDA_VERSION1
#endif

#ifndef METADATALENGTH
#if FB_API_VER >= 40
#    define METADATALENGTH (63*4)
#else
#    define METADATALENGTH 31
#endif
#endif

#define RESET_ERRMSG do { IBG(errmsg)[0] = '\0'; IBG(sql_code) = 0; } while (0)

#define IB_STATUS (IBG(status))

#ifdef IBASE_DEBUG
#define IBDEBUG(a) php_printf("::: %s (%s:%d)\n", a, __FILE__, __LINE__);
#endif

#ifndef IBDEBUG
#define IBDEBUG(a)
#endif

extern int le_link, le_plink, le_trans;

#define LE_LINK  "Firebird/InterBase link"
#define LE_PLINK "Firebird/InterBase persistent link"
#define LE_TRANS "Firebird/InterBase transaction"
#define LE_EVENT "Firebird/InterBase event"
#define LE_BLOB  "Firebird/InterBase blob"
#define LE_QUERY "Firebird/InterBase query"
#define LE_SCVH  "Firebird/InterBase service manager handle"

#define MAX_ERRMSG (1024*4)

#define IB_DEF_DATE_FMT "Y-m-d"
#define IB_DEF_TIME_FMT "H:i:s"

/* this value should never be > USHRT_MAX */
#define IBASE_BLOB_SEG 4096

ZEND_BEGIN_MODULE_GLOBALS(ibase)
	ISC_STATUS status[20];
	zend_resource *default_link;
	zend_long num_links, num_persistent;
	char errmsg[MAX_ERRMSG];
	zend_long sql_code;
	zend_long default_trans_params;
	zend_long default_lock_timeout; // only used togetger with trans_param IBASE_LOCK_TIMEOUT
	zend_long legacy_flags; // bitmask of php_interbase_legacy_option
	zend_long warnings; // bitmask of php_interbase_warning_option
	/* The five ibase.*format strings, held here so the per-cell and per-parameter
	 * paths read a pointer instead of doing an ini hash lookup for every value. */
	char *dateformat;
	char *timeformat;
	char *timestampformat;
	char *timeformat_tz;
	char *timestampformat_tz;
	void *get_master_interface;
	void *master_instance;
	/* One IStatus for every OO API call, reset before each. Its error strings stay
	 * valid until the next call, the same as the isc_* calls' strings in fbclient's
	 * own buffer, so IB_STATUS can point into it. */
	void *status_instance;
	void *get_statement_interface;
	int client_version;
	int client_major_version;
	int client_minor_version;
	/* Event handlers of this request, checked when PHP's VM is interrupted */
	struct event *event_list;
	/* set while handlers run, so an interrupt inside a handler doesn't start another round */
	zend_bool in_event_interrupt;
ZEND_END_MODULE_GLOBALS(ibase)

ZEND_EXTERN_MODULE_GLOBALS(ibase)

typedef struct {
	isc_db_handle handle;
	struct tr_list *tr_list;
	unsigned short dialect;
} ibase_db_link;

typedef struct {
	isc_tr_handle handle;
	unsigned short link_cnt;
	unsigned long affected_rows;
	ibase_db_link *db_link[1]; /* last member */
} ibase_trans;

typedef struct tr_list {
	ibase_trans *trans;
	struct tr_list *next;
} ibase_tr_list;

typedef struct {
	isc_blob_handle bl_handle;
	unsigned short type;
	ISC_QUAD bl_qd;
} ibase_blob;

/* A flag shared between PHP's thread and the client library's event thread */
#if PHP_VERSION_ID >= 80200
typedef zend_atomic_bool ibase_atomic_bool;
# define IBASE_ATOMIC_INIT(p, v) zend_atomic_bool_init(p, v)
# define IBASE_ATOMIC_SET(p, v) zend_atomic_bool_store(p, v)
# define IBASE_ATOMIC_GET(p) zend_atomic_bool_load(p)
# define IBASE_ATOMIC_XCHG(p, v) zend_atomic_bool_exchange(p, v)
#else
/* PHP < 8.2 has no zend_atomic: use the compiler's atomics, as zend_atomic.h does */
typedef volatile zend_bool ibase_atomic_bool;
# define IBASE_ATOMIC_INIT(p, v) (*(p) = (v))
# if defined(_MSC_VER)
#  include <intrin.h>
#  define IBASE_ATOMIC_SET(p, v) ((void)_InterlockedExchange8((volatile char *)(p), (char)(v)))
#  define IBASE_ATOMIC_GET(p) ((zend_bool)_InterlockedOr8((volatile char *)(p), 0))
#  define IBASE_ATOMIC_XCHG(p, v) ((zend_bool)_InterlockedExchange8((volatile char *)(p), (char)(v)))
# elif defined(__GNUC__) || defined(__clang__)
#  define IBASE_ATOMIC_SET(p, v) __atomic_store_n((p), (v), __ATOMIC_SEQ_CST)
#  define IBASE_ATOMIC_GET(p) __atomic_load_n((p), __ATOMIC_SEQ_CST)
#  define IBASE_ATOMIC_XCHG(p, v) __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
# else
#  warning "No atomic operations for this compiler, event handlers may misbehave"
#  define IBASE_ATOMIC_SET(p, v) (*(p) = (v))
#  define IBASE_ATOMIC_GET(p) (*(p))
static zend_always_inline zend_bool IBASE_ATOMIC_XCHG(volatile zend_bool *p, zend_bool v)
{
	zend_bool old = *p;
	*p = v;
	return old;
}
# endif
#endif

typedef struct event {
	ibase_db_link *link;
	zend_resource* link_res;
	ISC_LONG event_id;
	unsigned short event_count;
	char **events;
    unsigned char *event_buffer, *result_buffer;
	zval callback;
	void *thread_ctx;
	/* this event's resource and the next one in IBG(event_list) */
	zend_resource *res;
	struct event *next;
	enum event_state { NEW, ACTIVE, DEAD } state;
	unsigned short buffer_size;
	/* The client library posts events on a thread of its own, which must not run PHP code.
	 * It copies the counts to posted_buffer, sets posted and interrupts PHP's VM; the
	 * callback then runs on PHP's thread (see _php_ibase_interrupt()). */
	unsigned char *posted_buffer;
	ibase_atomic_bool posted;
	ibase_atomic_bool *vm_interrupt;
} ibase_event;

typedef struct {
	unsigned short vary_length;
	char vary_string[1];
} IBVARY;

/* sql variables union
 * used for convert and binding input variables
 */
typedef struct {
	union {
#ifdef SQL_BOOLEAN
		FB_BOOLEAN bval;
#endif
		float fval;
		double dval;
		ISC_INT64 lval;
		ISC_QUAD qval;
		ISC_TIMESTAMP tsval;
		ISC_DATE dtval;
		ISC_TIME tmval;
#if FB_API_VER >= 40
		ISC_TIME_TZ tmval_tz;
		ISC_TIMESTAMP_TZ tsval_tz;
#endif
	} val;
	short nullind;
} BIND_BUF;

typedef struct _ib_query {
	ibase_db_link *link;
	ibase_trans *trans;
	zend_resource *trans_res;
	zend_resource *res;
	isc_stmt_handle stmt;
	XSQLDA *in_sqlda, *out_sqlda;
	unsigned short type, has_more_rows, is_open;
	unsigned short dialect;
	char *query;
	ISC_UCHAR statement_type;
	BIND_BUF *bind_buf;
	ISC_SHORT *out_nullind;
	/* Output sqltypes as the server described them, before CHAR is coerced to VARCHAR for
	 * the fetch. ibase_field_info() reports from here, so it still says CHAR. */
	ISC_SHORT *out_sql_types;
	ISC_SHORT *sql_types;
	ISC_SHORT *sql_lens;
	ISC_USHORT in_fields_count, out_fields_count;
	HashTable *ht_aliases, *ht_ind; // Precomputed for ibase_fetch_*()
	/* DateTime that fetched date values are cloned from, and the zone it was made in:
	 * a Firebird zone id, or IBASE_DATE_ZONE_UTC */
	zend_object *date_template;
	int date_template_zone;
	/* DateTimeZone('UTC') that date strings bound to zone-less columns are parsed in;
	 * IS_UNDEF until first needed (ecalloc zeroes it, and IS_UNDEF is 0) */
	zval utc_zone;
	int was_result_once;
} ibase_query;

/* ibase_query.date_template_zone value besides Firebird's zone ids, which are 0..65535 */
#define IBASE_DATE_ZONE_UTC     -2

/* transaction access mode */
enum php_interbase_trans_option {
	PHP_IBASE_DEFAULT            = 0,
	PHP_IBASE_WRITE              = 1,
	PHP_IBASE_READ               = 2,
	/* transaction isolation level */
	PHP_IBASE_CONCURRENCY        = 4,
	PHP_IBASE_COMMITTED          = 8,
		PHP_IBASE_REC_NO_VERSION = 32,
		PHP_IBASE_REC_VERSION    = 64,
	PHP_IBASE_CONSISTENCY        = 16,
	/* transaction lock resolution */
	PHP_IBASE_WAIT               = 128,
	PHP_IBASE_NOWAIT             = 256,
		PHP_IBASE_LOCK_TIMEOUT   = 512,
};

/* fetch flags */
enum php_interbase_fetch_option {
	PHP_IBASE_FETCH_BLOBS        = 1,
	PHP_IBASE_UNIXTIME           = 4,
	PHP_IBASE_PHPDATE            = 8,
};

/*
 * ibase.legacy_flags: which pre-rewrite behaviours to keep. All on by default (-1, so
 * flags added later are on too); set LEGACY_NONE for the fixed behaviour. php.ini needs a
 * number, not these names -- they are registered in MINIT, after php.ini is parsed.
 */
#define PHP_IBASE_LEGACY_ALL (-1)

enum php_interbase_legacy_option {
	PHP_IBASE_LEGACY_NONE          = 0,
	/* IBASE_UNIXTIME as it was: converted via mktime(), so the server's system timezone
	 * rather than date.timezone, and applied to TIME columns too, where a date-less value
	 * comes back as a negative timestamp in 1969-1970 */
	PHP_IBASE_LEGACY_UNIXTIME = 1,
	/* ibase_query() / ibase_execute() return the number of affected rows (or true when
	 * 0) for INSERT / UPDATE / DELETE / EXECUTE PROCEDURE without output, and store it
	 * for ibase_affected_rows(). Reading the count costs a round trip per statement.
	 * Off: they return the query handle for every statement, the count is not read, and
	 * ibase_query_affected_rows() asks for it on demand. */
	PHP_IBASE_LEGACY_QUERY_RESULT = 2,
	/* ibase_restore() takes the database first and the backup file second, the
	 * reverse of ibase_backup() and of the documented order, which is the only
	 * order that worked before. Off: the backup file first, as documented. */
	PHP_IBASE_LEGACY_RESTORE_ARGS = 4,
};

/*
 * ibase.warnings: optional notices about things the extension does silently. All off by
 * default (0); -1 turns on every one, including any added later. Like legacy_flags,
 * php.ini needs a number, not these names.
 */
#define PHP_IBASE_WARN_ALL (-1)

enum php_interbase_warning_option {
	PHP_IBASE_WARN_NONE           = 0,
	/* warn if ibase_execute() closes an open cursor */
	PHP_IBASE_WARN_IMPLICIT_CLOSE = 1,
};

enum php_interbase_query_option {
	PHP_IBASE_CREATE = 0,
};

#define IBG(v) ZEND_MODULE_GLOBALS_ACCESSOR(ibase, v)

#if defined(ZTS) && defined(COMPILE_DL_INTERBASE)
ZEND_TSRMLS_CACHE_EXTERN()
#endif

#define BLOB_ID_LEN     18
#define BLOB_ID_MASK    "0x%" LL_MASK "x"

#define BLOB_INPUT      1
#define BLOB_OUTPUT     2

#ifdef PHP_WIN32
// Case switch, because of troubles on Windows and PHP 8.0
#if PHP_VERSION_ID < 80000
   #define LL_MASK "I64"
#else
   #define LL_MASK "ll"
#endif
#define LL_LIT(lit) lit ## I64
typedef void (__stdcall *info_func_t)(char*);
#else
#define LL_MASK "ll"
#define LL_LIT(lit) lit ## ll
typedef void (*info_func_t)(char*);
#endif

void _php_ibase_error(void);
void _php_ibase_module_error(const char *, ...)
	PHP_ATTRIBUTE_FORMAT(printf,1,2);

/* determine if a resource is a link or transaction handle */
#define PHP_IBASE_LINK_TRANS(zv, lh, th)                                                    \
		do {                                                                                \
			if (!zv) {                                                                      \
				lh = (ibase_db_link *)zend_fetch_resource2(                                 \
					IBG(default_link), LE_LINK, le_link, le_plink);                         \
			} else {                                                                        \
				_php_ibase_get_link_trans(INTERNAL_FUNCTION_PARAM_PASSTHRU, zv, &lh, &th);  \
			}                                                                               \
			if (lh == NULL || SUCCESS != _php_ibase_def_trans(lh, &th)) { RETURN_FALSE; }   \
		} while (0)

int _php_ibase_def_trans(ibase_db_link *ib_link, ibase_trans **trans);
void _php_ibase_get_link_trans(INTERNAL_FUNCTION_PARAMETERS, zval *link_id,
	ibase_db_link **ib_link, ibase_trans **trans);

/* provided by ibase_query.c */
void php_ibase_query_minit(INIT_FUNC_ARGS);

/* provided by ibase_blobs.c */
void php_ibase_blobs_minit(INIT_FUNC_ARGS);
int _php_ibase_string_to_quad(char const *id, ISC_QUAD *qd);
zend_string *_php_ibase_quad_to_string(ISC_QUAD const qd);
int _php_ibase_blob_get(zval *return_value, ibase_blob *ib_blob, zend_ulong max_len);
int _php_ibase_blob_add(zval *string_arg, ibase_blob *ib_blob);

/* provided by ibase_events.c */
void php_ibase_events_minit(INIT_FUNC_ARGS);
void _php_ibase_free_event(ibase_event *event);

/* provided by ibase_service.c */
void php_ibase_service_minit(INIT_FUNC_ARGS);

#ifdef __cplusplus
extern "C" {
#endif

void _php_ibase_insert_alias(HashTable *ht, const char *alias);

#ifdef __cplusplus
}
#endif

#ifndef max
#define max(a,b) ((a)>(b)?(a):(b))
#endif

#ifdef PHP_DEBUG
void fbp_dump_buffer(int len, const unsigned char *buffer);
void fbp_dump_buffer_raw(int len, const unsigned char *buffer);
#endif

void fbp_error_ex(long level, const char *, ...)
    PHP_ATTRIBUTE_FORMAT(printf,2,3);

#ifdef PHP_WIN32
#define fbp_fatal(msg, ...)   fbp_error_ex(E_ERROR,   msg " (%s:%d)\n", ## __VA_ARGS__, __FILE__, __LINE__)
#define fbp_warning(msg, ...) fbp_error_ex(E_WARNING, msg " (%s:%d)\n", ## __VA_ARGS__, __FILE__, __LINE__)
#define fbp_notice(msg, ...)  fbp_error_ex(E_NOTICE,  msg " (%s:%d)\n", ## __VA_ARGS__, __FILE__, __LINE__)
#else
#define fbp_fatal(msg, ...)   fbp_error_ex(E_ERROR,   msg " (%s:%d)\n" __VA_OPT__(,) __VA_ARGS__, __FILE__, __LINE__)
#define fbp_warning(msg, ...) fbp_error_ex(E_WARNING, msg " (%s:%d)\n" __VA_OPT__(,) __VA_ARGS__, __FILE__, __LINE__)
#define fbp_notice(msg, ...)  fbp_error_ex(E_NOTICE,  msg " (%s:%d)\n" __VA_OPT__(,) __VA_ARGS__, __FILE__, __LINE__)
#endif

typedef ISC_STATUS (ISC_EXPORT *fb_get_statement_interface_t)(
	ISC_STATUS* status_vector, void* db_handle, isc_stmt_handle* stmt_handle
);

typedef void* (ISC_EXPORT *fb_get_master_interface_t)(void);

#endif /* PHP_IBASE_INCLUDES_H */
