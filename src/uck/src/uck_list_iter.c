/******************************************************************************
 * File Name: uck_list_iter.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   6/15/2005
 * Modified:  $Id: uck_list_iter.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to uck_list_iter.h
 * 
 ******************************************************************************
 */
#include <stdlib.h>
#include <string.h>

#include <ctypes.h>
__RCSID("$Id: uck_list_iter.c 4087 2005-08-02 20:34:51Z njones $");

#include <uck_list_iter.h>

static uck_li_t*   uck_li_next(uck_li_t *li);
static uck_li_t*   uck_li_prev(uck_li_t *li);
static void        uck_li_finish(uck_li_t *li);
static uck_li_t*   uck_li_remove(uck_li_t *li, void **data);
static void*       uck_li_data(uck_li_t *li);
static uck_li_t*   uck_li_fwd_first(uck_li_t *li);
static uck_li_t*   uck_li_rev_first(uck_li_t *li);
static uck_li_t*   uck_li_moveto(uck_li_t *li, uck_linklist_t ll);

/* defaults to forward */
static const struct uck_li_ops uck_li_iter_ops = {
	.iterop_next = uck_li_next,
	.iterop_finish = uck_li_finish,
	.iterop_remove = uck_li_remove,
	.iterop_data = uck_li_data,
	.iterop_first = uck_li_fwd_first,
	.iterop_moveto = uck_li_moveto,
};

static uck_li_t*
uck_li_next(uck_li_t *li)
{
	li->index = uck_ll_next(li->index);

	if(NULL == li->index){
		UCK_ITER_FINISH(li);
		return NULL;
	}

	return li;
}

static uck_li_t*
uck_li_prev(uck_li_t *li)
{
	li->index = uck_ll_prev(li->index);

	if(NULL == li->index){
		UCK_ITER_FINISH(li);
		return NULL;
	}

	return li;
}

static void
uck_li_finish(uck_li_t *li)
{
	if(NULL == li)
		return;

	if(li->alloc)
		free(li);
	else
		memset(li, 0x00, sizeof(*li));
}

static uck_li_t*
uck_li_remove(uck_li_t *li, void **data)
{
	uck_linklist_entry_t le;
	uck_linklist_t old_ll;

	le = li->index;
	old_ll = li->ll;

	/* advance to the next one */
	li = UCK_ITER_NEXT(li);

	/* do the ll remove */
	if (data != NULL)
		*data = uck_ll_data(le);

	uck_ll_remove_and_free(old_ll, le);

	return li;
}

static void*
uck_li_data(uck_li_t* li)
{
	return uck_ll_data(li->index);
}

static uck_li_t*
uck_li_fwd_first(uck_li_t *li)
{
	li->index = uck_ll_head(li->ll);

	return li;
}

static uck_li_t*
uck_li_rev_first(uck_li_t *li)
{
	li->index = uck_ll_tail(li->ll);

	return li;
}

static uck_li_t*
uck_li_moveto(uck_li_t *li, uck_linklist_t ll)
{
	uck_linklist_entry_t le;
	uck_linklist_t old_ll;

	le = li->index;
	old_ll = li->ll;

	/* advance to the next one */
	li = UCK_ITER_NEXT(li);

	/* do the remove */
	uck_ll_remove(old_ll, le);

	/* insert in the other list at the head */
	uck_ll_insert_elem(ll, le);

	return li;
}

static void
uck_li_fwd_init(uck_li_t *li)
{
	li->index = uck_ll_head(li->ll);
}

static void
uck_li_rev_init(uck_li_t *li)
{
	/* set the start */
	li->index = uck_ll_tail(li->ll);

	/* set the operations */
	li->ops.iterop_next  = uck_li_prev;
	li->ops.iterop_first = uck_li_rev_first;
}

uck_li_t*
uck_list_iter_init(uck_linklist_t ll, uck_iter_type_t type, uck_li_t *li)
{

	memset(li, 0x00, sizeof(*li));

	if(NULL == ll || 0 == uck_ll_size(ll))
		goto error;

	li->ll = ll;
	li->ops = uck_li_iter_ops;

	switch(type){
		case UCK_ITER_FWD:
			uck_li_fwd_init(li);
			break;

		case UCK_ITER_REV:
			uck_li_rev_init(li);
			break;

		default:
			abort();
			exit(1);
	}

	return li;

error:
	return NULL;
}

uck_li_t *
uck_list_iter_create(uck_linklist_t ll, uck_iter_type_t type)
{
	uck_li_t *li, *init;

	li = malloc(sizeof(*li));

	init = uck_list_iter_init(ll, type, li);

	if(NULL == init){
		free(li);
		goto error;
	}

	init->alloc = TRUE;
	return init;

error:
	return NULL;
}
