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
   | Authors: Ard Biesheuvel <a.k.biesheuvel@its.tudelft.nl>              |
   |          Martin Köditz <martin.koeditz@it-syn.de>                    |
   +----------------------------------------------------------------------+
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"
#include "zend_exceptions.h"

/*
* Since PHP 8 we have troubles building sources on Windows,
* because of missing TSRMLS_FETCH_FROM_CTX and TSRMLS_SET_CTX symbols.
*/
#if PHP_VERSION_ID >= 80000
# define FBIRD_TSRMLS_FETCH_FROM_CTX(user_data)
# define FBIRD_TSRMLS_SET_CTX(user_data)
#else
# define FBIRD_TSRMLS_FETCH_FROM_CTX(user_data) TSRMLS_FETCH_FROM_CTX(user_data)
# define FBIRD_TSRMLS_SET_CTX(user_data) TSRMLS_SET_CTX(user_data)
#endif

#if HAVE_IBASE

#include "php_interbase.h"
#include "php_ibase_includes.h"

/* Exceptions set aside during one interrupt, chained, and where the first one was thrown */
typedef struct {
	zend_object *ex;
	const zend_op *opline;
} ibase_event_thrown;

static int le_event;

static void _php_ibase_event_free(unsigned char *event_buf, unsigned char *result_buf) /* {{{ */
{
	isc_free(event_buf);
	isc_free(result_buf);
}
/* }}} */

void _php_ibase_free_event(ibase_event *event) /* {{{ */
{
	unsigned short i;

	event->state = DEAD;

	if (event->link != NULL) {
		zend_list_delete(event->link_res);
		if (event->link->handle != 0 &&
				isc_cancel_events(IB_STATUS, &event->link->handle, &event->event_id)) {
			_php_ibase_error();
		}
	}

	if (Z_TYPE(event->callback) != IS_UNDEF) {
		zval_ptr_dtor(&event->callback);
		ZVAL_UNDEF(&event->callback);

		_php_ibase_event_free(event->event_buffer,event->result_buffer);
		if (event->posted_buffer) {
			pefree(event->posted_buffer, 1);
			event->posted_buffer = NULL;
		}

		for (i = 0; i < event->event_count; ++i) {
			if (event->events[i]) {
				efree(event->events[i]);
			}
		}
		efree(event->events);
	}
}
/* }}} */

static void _php_ibase_free_event_rsrc(zend_resource *rsrc) /* {{{ */
{
	ibase_event *e = (ibase_event *) rsrc->ptr, **node;

	_php_ibase_free_event(e);

	for (node = &IBG(event_list); *node; node = &(*node)->next) {
		if (*node == e) {
			*node = e->next;
			break;
		}
	}
	efree(e);
}
/* }}} */

static void (*prev_interrupt_function)(zend_execute_data *execute_data);
static void _php_ibase_interrupt(zend_execute_data *execute_data);

void php_ibase_events_minit(INIT_FUNC_ARGS) /* {{{ */
{
	le_event = zend_register_list_destructors_ex(_php_ibase_free_event_rsrc, NULL,
		LE_EVENT, module_number);

	prev_interrupt_function = zend_interrupt_function;
	zend_interrupt_function = _php_ibase_interrupt;
}
/* }}} */

static void _php_ibase_event_block(ibase_db_link *ib_link, unsigned short count,
    char **events, unsigned short *l, unsigned char **event_buf, unsigned char **result_buf)
{
    ISC_STATUS dummy_result[20];
    ISC_ULONG dummy_count[15];

    /**
	 * Unfortunately, there's no clean and portable way in C to pass arguments to
	 * a variadic function if you don't know the number of arguments at compile time.
	 * (And even if there were a way, the Interbase API doesn't provide a version of
	 * this function that takes a va_list as an argument)
	 *
	 * In this case, the number of arguments is limited to 18 by the underlying API,
	 * so we can work around it.
	 */

    *l = (unsigned short) isc_event_block(event_buf, result_buf, count, events[0],
        events[1], events[2], events[3], events[4], events[5], events[6], events[7],
        events[8], events[9], events[10], events[11], events[12], events[13], events[14]);

    /**
	 * Currently, this is the only way to correctly initialize an event buffer.
	 * This is clearly something that should be fixed, cause the semantics of
	 * isc_wait_for_event() indicate that it blocks until an event occurs.
	 * If the Firebird people ever fix this, these lines should be removed,
	 * otherwise, events will have to fire twice before ibase_wait_event() returns.
	 */

    isc_wait_for_event(dummy_result, &ib_link->handle, *l, *event_buf, *result_buf);
    isc_event_counts(dummy_count, *l, *event_buf, *result_buf);
}
/* }}} */

/* {{{ proto string ibase_wait_event([resource link_identifier,] string event [, string event [, ...]])
   Waits for any one of the passed Interbase events to be posted by the database, and returns its name */
PHP_FUNCTION(ibase_wait_event)
{
	zval *args;
	ibase_db_link *ib_link;
	int num_args;
	unsigned char *event_buffer, *result_buffer;
	char *events[15];
	unsigned short i = 0, event_count = 0, buffer_size;
	ISC_ULONG occurred_event[15];

	RESET_ERRMSG;

	/* no more than 15 events */
	if (ZEND_NUM_ARGS() < 1 || ZEND_NUM_ARGS() > 16) {
		WRONG_PARAM_COUNT;
	}

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "+", &args, &num_args) == FAILURE) {
		return;
	}

	if (Z_TYPE(args[0]) == IS_RESOURCE) {
		if ((ib_link = (ibase_db_link *)zend_fetch_resource2_ex(&args[0], "InterBase link", le_link, le_plink)) == NULL) {
			RETURN_FALSE;
		}
		i = 1;
	} else {
		if (ZEND_NUM_ARGS() > 15) {
			WRONG_PARAM_COUNT;
		}
		if ((ib_link = (ibase_db_link *)zend_fetch_resource2(IBG(default_link), "InterBase link", le_link, le_plink)) == NULL) {
			RETURN_FALSE;
		}
	}

	for (; i < ZEND_NUM_ARGS(); ++i) {
		convert_to_string_ex(&args[i]);
		events[event_count++] = Z_STRVAL(args[i]);
	}

	/* fills the required data structure with information about the events */
	_php_ibase_event_block(ib_link, event_count, events, &buffer_size, &event_buffer, &result_buffer);

	/* now block until an event occurs */
	if (isc_wait_for_event(IB_STATUS, &ib_link->handle, buffer_size, event_buffer, result_buffer)) {
		_php_ibase_error();
		_php_ibase_event_free(event_buffer,result_buffer);
		RETURN_FALSE;
	}

	/* find out which event occurred */
	isc_event_counts(occurred_event, buffer_size, event_buffer, result_buffer);
	for (i = 0; i < event_count; ++i) {
		if (occurred_event[i]) {
			zend_string *result = zend_string_init(events[i], strlen(events[i]), 0);
			_php_ibase_event_free(event_buffer,result_buffer);
			RETURN_STR(result);
		}
	}

	/* If we reach this line, isc_wait_for_event() did return, but we don't know
	   which event fired. */
	_php_ibase_event_free(event_buffer,result_buffer);
	RETURN_FALSE;
}
/* }}} */

static void _php_ibase_callback(void *arg, ISC_USHORT buffer_size, const ISC_UCHAR *result_buf) /* {{{ */
{
	ibase_event *event = arg;

	/**
	 * This function is called by the client library on a thread of its own, so it must not
	 * touch PHP: calling into the engine here crashes, or fails with "Maximum call stack size
	 * reached" since PHP 8.3. Keep the counts and interrupt PHP's VM, which then calls
	 * _php_ibase_interrupt() on PHP's thread.
	 *
	 * The client library also calls this when the event is first registered and when it is
	 * cancelled (without a buffer); the first call is told apart by the NEW state.
	 */
	if (event->state == DEAD || result_buf == NULL || buffer_size == 0) {
		return;
	}

	memcpy(event->posted_buffer, result_buf, MIN(buffer_size, event->buffer_size));
	IBASE_ATOMIC_SET(&event->posted, 1);
	IBASE_ATOMIC_SET(event->vm_interrupt, 1);
}
/* }}} */

/* A handler threw: set the exception aside, chained to any earlier one, so the other
 * handlers run; the interrupt rethrows it. Returns 0 on exit(), which stops everything. */
static zend_bool _php_ibase_event_set_aside(ibase_event_thrown *thrown) /* {{{ */
{
#if PHP_VERSION_ID >= 80000
	if (zend_is_unwind_exit(EG(exception))) {
		return 0;
	}
#endif
	if (thrown->ex) {
		zend_exception_set_previous(EG(exception), thrown->ex);
	} else {
		/* PHP finds the catch by this; a later throw in a handler overwrites it */
		thrown->opline = EG(opline_before_exception);
	}
	thrown->ex = EG(exception);
	EG(exception) = NULL;
	return 1;
}
/* }}} */

/* Handle one posted event on PHP's thread */
static void _php_ibase_event_dispatch(ibase_event *event, ibase_event_thrown *thrown) /* {{{ */
{
	if (event->state == ACTIVE) {
		unsigned short i;
		ISC_ULONG occurred_event[15];
		zval return_value, args[2];

		/* copy the updated results into the result buffer */
		memcpy(event->result_buffer, event->posted_buffer, event->buffer_size);

		/* find out which events occurred, and call the handler for each of them */
		isc_event_counts(occurred_event, event->buffer_size, event->event_buffer, event->result_buffer);
		for (i = 0; i < event->event_count; ++i) {
			if (!occurred_event[i]) {
				continue;
			}

			ZVAL_STRING(&args[0], event->events[i]);
			ZVAL_RES(&args[1], event->link_res);

			/* call the callback provided by the user */
			if (SUCCESS != call_user_function(NULL, NULL,
					&event->callback, &return_value, 2, args)) {
				zval_ptr_dtor(&args[0]);
				_php_ibase_module_error("Error calling event callback");
				event->state = DEAD;
				return;
			}
			zval_ptr_dtor(&args[0]);

			if (EG(exception) && !_php_ibase_event_set_aside(thrown)) {
				break;
			}

			if (Z_TYPE(return_value) == IS_FALSE || event->state == DEAD || event->link == NULL) {
				zval_ptr_dtor(&return_value);
				event->state = DEAD;
				return;
			}
			zval_ptr_dtor(&return_value);
		}
	} else if (event->state != NEW) {
		return;
	}

	/* re-register the event */
	event->state = ACTIVE;
	if (isc_que_events(IB_STATUS, &event->link->handle, &event->event_id, event->buffer_size,
		event->event_buffer,_php_ibase_callback, (void *)event)) {

		_php_ibase_error();
		event->state = DEAD;
	}
}
/* }}} */

/* Runs on PHP's thread when the VM was interrupted: call the handlers of posted events */
static void _php_ibase_interrupt(zend_execute_data *execute_data) /* {{{ */
{
	ibase_event *event;
	zend_resource *res;
	ibase_event_thrown thrown = { NULL, NULL };

	/* An interrupt inside a handler: the round already running picks up its events */
	if (!IBG(in_event_interrupt)) {
		IBG(in_event_interrupt) = 1;

		/* An exception may already be on its way, e.g. thrown by a handler of the round
		 * that just ended. No other interrupt may come, so set it aside like the handlers'
		 * ones and run the handlers now, as PHP's GC does around destructors. */
		if (EG(exception)) {
			_php_ibase_event_set_aside(&thrown);
		}

		/* A handler may free events or register new ones, so look from the start again
		 * after each. Stops on exit(), which leaves an exception pending. */
		while (!EG(exception)) {
			for (event = IBG(event_list); event; event = event->next) {
				if (IBASE_ATOMIC_XCHG(&event->posted, 0)) {
					break;
				}
			}
			if (!event) {
				break;
			}

			/* keep the event alive while its handler runs */
			res = event->res;
			GC_ADDREF(res);
			_php_ibase_event_dispatch(event, &thrown);
			zend_list_delete(res);
		}

		/* rethrow what handlers threw, see _php_ibase_event_set_aside() */
		if (thrown.ex) {
			if (EG(exception)) {
				zend_exception_set_previous(EG(exception), thrown.ex);
			} else {
				EG(exception) = thrown.ex;
				EG(opline_before_exception) = thrown.opline;
			}
		}
		IBG(in_event_interrupt) = 0;
	}

	if (prev_interrupt_function) {
		prev_interrupt_function(execute_data);
	}
}
/* }}} */

/* {{{ proto resource ibase_set_event_handler([resource link_identifier,] callback handler, string event [, string event [, ...]])
   Register the callback for handling each of the named events */
PHP_FUNCTION(ibase_set_event_handler)
{
	/**
	 * The callback passed to this function should take an event name (string) and a
	 * link resource id (int) as arguments. The value returned from the function is
	 * used to determine if the event handler should remain set.
	 */
	zval *args, *cb_arg;
	ibase_db_link *ib_link;
	ibase_event *event;
	unsigned short i = 1, buffer_size;
	int num_args;
	zend_resource *link_res;

	RESET_ERRMSG;

	/* Minimum and maximum number of arguments allowed */
	if (ZEND_NUM_ARGS() < 2 || ZEND_NUM_ARGS() > 17) {
		WRONG_PARAM_COUNT;
	}

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "+", &args, &num_args) == FAILURE) {
		return;
	}

	/* get a working link */
	if (Z_TYPE(args[0]) != IS_STRING) {
		/* resource, callback, event_1 [, ... event_15]
		 * No more than 15 events
		 */
		if (ZEND_NUM_ARGS() < 3 || ZEND_NUM_ARGS() > 17) {
			WRONG_PARAM_COUNT;
		}

		cb_arg = &args[1];
		i = 2;

		if ((ib_link = (ibase_db_link *)zend_fetch_resource2_ex(&args[0], "InterBase link", le_link, le_plink)) == NULL) {
			RETURN_FALSE;
		}

		link_res = Z_RES(args[0]);

	} else {
		/* callback, event_1 [, ... event_15]
		 * No more than 15 events
		 */
		if (ZEND_NUM_ARGS() < 2 || ZEND_NUM_ARGS() > 16) {
			WRONG_PARAM_COUNT;
		}

		cb_arg = &args[0];

		if ((ib_link = (ibase_db_link *)zend_fetch_resource2(IBG(default_link), "InterBase link", le_link, le_plink)) == NULL) {
			RETURN_FALSE;
		}
		link_res = IBG(default_link);
	}

	/* get the callback */
	if (!zend_is_callable(cb_arg, 0, NULL)) {
		zend_string *cb_name = zend_get_callable_name(cb_arg);
		_php_ibase_module_error("Callback argument %s is not a callable function", ZSTR_VAL(cb_name));
		zend_string_release_ex(cb_name, 0);
		RETURN_FALSE;
	}

	/* allocate the event resource */
	event = (ibase_event *) safe_emalloc(sizeof(ibase_event), 1, 0);
	FBIRD_TSRMLS_SET_CTX(event->thread_ctx);
	event->link_res = link_res;
	GC_ADDREF(link_res);
	event->link = ib_link;
	event->event_count = 0;
	event->state = NEW;
	event->events = (char **) safe_emalloc(sizeof(char *), 15, 0);

	ZVAL_DUP(&event->callback, cb_arg);

	for (; i < 15; ++i) {
		if (i < ZEND_NUM_ARGS()) {
			convert_to_string_ex(&args[i]);
			event->events[event->event_count++] = estrdup(Z_STRVAL(args[i]));
		} else {
			event->events[i] = NULL;
		}
	}

	/* fills the required data structure with information about the events */
	_php_ibase_event_block(ib_link, event->event_count, event->events,
		&buffer_size, &event->event_buffer, &event->result_buffer);

	/* filled by the client library's thread, see _php_ibase_callback() */
	event->buffer_size = buffer_size;
	event->posted_buffer = pemalloc(buffer_size, 1);
	IBASE_ATOMIC_INIT(&event->posted, 0);
	event->vm_interrupt = &EG(vm_interrupt);

	/* now register the events with the Interbase API */
	if (isc_que_events(IB_STATUS, &ib_link->handle, &event->event_id, buffer_size,
		event->event_buffer,_php_ibase_callback, (void *)event)) {

		_php_ibase_error();
		pefree(event->posted_buffer, 1);
		efree(event);
		RETURN_FALSE;
	}

	RETVAL_RES(zend_register_resource(event, le_event));
	Z_TRY_ADDREF_P(return_value);

	event->res = Z_RES_P(return_value);
	event->next = IBG(event_list);
	IBG(event_list) = event;
}
/* }}} */

/* {{{ proto bool ibase_free_event_handler(resource event)
   Frees the event handler set by ibase_set_event_handler() */
PHP_FUNCTION(ibase_free_event_handler)
{
	zval *event_arg;

	RESET_ERRMSG;

	if (SUCCESS == zend_parse_parameters(ZEND_NUM_ARGS(), "r", &event_arg)) {
		ibase_event *event;

		event = (ibase_event *)zend_fetch_resource_ex(event_arg, "Interbase event", le_event);

		event->state = DEAD;

		zend_list_delete(Z_RES_P(event_arg));
		RETURN_TRUE;
	} else {
		RETURN_FALSE;
	}
}
/* }}} */

#endif /* HAVE_IBASE */
