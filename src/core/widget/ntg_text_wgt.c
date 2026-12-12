#include "ntg.h"
#include <math.h>
#include <stdlib.h>
#include "shared/ntg_shared_internal.h"
#include <string.h>
#include <assert.h>

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* STATIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

#define DEFAULT_SIZE 1

static struct ntg_str_view
next_row_no_wrap(
        struct ntg_str_view text,
        struct ntg_str_view curr_row,
        size_t max_len_utf32,
        size_t* out_len_utf32);

static struct ntg_str_view
next_row_char_wrap(
        struct ntg_str_view text,
        struct ntg_str_view curr_row,
        size_t max_len_utf32,
        size_t* out_len_utf32);

static struct ntg_str_view
next_row_word_wrap(
        struct ntg_str_view text,
        struct ntg_str_view curr_row,
        size_t max_len_utf32,
        size_t* out_len_utf32);

// static struct ntg_str_view
// next_row_word_wrap(
//         struct ntg_str_view text,
//         struct ntg_str_view curr_row,
//         size_t max_len_utf32,
//         size_t* out_len_utf32,
//         size_t* out_space_count,
//         size_t* out_max_word_len_utf32);

/* ========================================================================== */
/* TYPES */
/* ========================================================================== */

struct ntg_str_view
ntg_text_wrap_next_row(
        struct ntg_str_view text,
        struct ntg_str_view curr_row,
        enum ntg_text_wrap wrap,
        size_t max_len_utf32,
        size_t* out_len_utf32)
{
    switch(wrap)
    {
        case NTG_TEXT_WRAP_NONE:
            return next_row_no_wrap(text, curr_row, max_len_utf32, out_len_utf32);
        case NTG_TEXT_WRAP_CHAR:
            return next_row_char_wrap(text, curr_row, max_len_utf32, out_len_utf32);
        case NTG_TEXT_WRAP_WORD:
            return next_row_word_wrap(text, curr_row, max_len_utf32, out_len_utf32);
        default:
            return next_row_no_wrap(text, curr_row, max_len_utf32, out_len_utf32);
    }
}

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

static int
measure_no_wrap(
        const char* text, size_t len,
        size_t indent,
        enum ntg_orient text_orient,
        enum ntg_orient orient,
        size_t for_size,
        struct ntg_widget_measure* out_measure);

static int
measure_char_wrap(
        const char* text, size_t len,
        size_t indent,
        enum ntg_orient text_orient,
        enum ntg_orient orient,
        size_t for_size,
        struct ntg_widget_measure* out_measure);

static int
measure_word_wrap(
        const char* text, size_t len,
        size_t indent,
        enum ntg_orient text_orient,
        enum ntg_orient orient,
        size_t for_size,
        struct ntg_widget_measure* out_measure);

static ntg_xy calculate_effective_scroll(const ntg_text_wgt* text_wgt);

static void update_widget_bg(ntg_text_wgt* text_wgt);

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* PROTECTED */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* TYPES */
/* ========================================================================== */

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

/* ------------------------------------------------------ */
/* OPTS */
/* ------------------------------------------------------ */

int ntg_text_wgt_set_opts(ntg_text_wgt* text_wgt, const struct ntg_text_wgt_opts* opts)
{
    if(!text_wgt) return NTG_ERR_INV_ARG;

    struct ntg_text_wgt_opts opts_final = (opts ? (*opts) : NTG_TEXT_WGT_OPTS_ZERO);

    uint16_t dirty = 0;

    if ((text_wgt->ro.opts.orient != opts_final.orient) ||
       (text_wgt->ro.opts.line_mode != opts_final.line_mode) ||
       (text_wgt->ro.opts.wrap != opts_final.wrap) ||
       (text_wgt->ro.opts.indent != opts_final.indent))
    {
        dirty |= NTG_WIDGET_DIRTY_FULL;
    }

    if(!nt_gfx_are_eql(text_wgt->ro.opts.gfx, opts_final.gfx) ||
       (text_wgt->ro.opts.prim_align != opts_final.prim_align) ||
       (text_wgt->ro.opts.sec_align != opts_final.sec_align))
    {
        dirty |= NTG_WIDGET_DIRTY_DRAW;
    }

    if(!dirty) return 0;

    /* Set new values */
    
    text_wgt->ro.opts = opts_final;

    update_widget_bg(text_wgt);

    ntg_widget_mark_dirty((ntg_widget*)text_wgt, dirty);

    return 0;
}

/* ------------------------------------------------------ */
/* TEXT */
/* ------------------------------------------------------ */

struct ntg_str_view ntg_text_wgt_get_text(const ntg_text_wgt* text_wgt)
{
    if(!text_wgt) return (struct ntg_str_view) {0};

    return (struct ntg_str_view) {
        .data = text_wgt->priv.utf8_text.data,
        .len = text_wgt->priv.utf8_text.size - 1 /* account for \0 */
    };
}

int ntg_text_wgt_set_text(ntg_text_wgt* text_wgt, const char* text, size_t len)
{
    if(!text_wgt) return NTG_ERR_INV_ARG;
    if(!text && len) return NTG_ERR_INV_ARG;
    if(len > NTG_TEXT_WGT_TEXT_MAX) return NTG_ERR_NO_CAP;

    if(!text || !len)
    {
        text = "";
        len = 0;
    }

    int status;

    status = uc_utf8_to_utf32((const uint8_t*)text, len, NULL, SIZE_MAX, 0, NULL);
    switch(status)
    {
        case 0:
            break;
        case UC_ERR_INV_SIZE:
        case UC_ERR_OVERLONG:
        case UC_ERR_SURROGATE:
        case UC_ERR_INV_CP:
        case UC_ERR_INV_SB:
        case UC_ERR_INV_CB:
            return NTG_ERR_BAD_UTF8;
        default:
            return NTG_ERR_UNEXPECTED;
    }

    struct ntg_char_vec* text_vec = &text_wgt->priv.utf8_text;
    struct ntg_str_view curr_text = ntg_text_wgt_get_text(text_wgt);

    /* Assume it's worth comparing because if text is different the len is probably different */
    if((text_vec->size > 0) && (curr_text.len == len) &&
        ((len == 0) || (memcmp(curr_text.data, text, len) == 0)))
    {
        return 0; /* Same text */
    }

    size_t req_cap = len + 1; /* include \0 */
    if(req_cap > text_vec->cap)
    {
        status = ntg_char_vec_prealloc(text_vec, req_cap - text_vec->cap);
        switch(status)
        {
            case 0: break;
            case GENC_ERR_ALLOC_FAIL:
                return NTG_ERR_ALLOC_FAIL;
            default:
                return NTG_ERR_UNEXPECTED;
        }
    }

    /* Empty but don't shrink, O(1) */
    ntg_char_vec_empty(text_vec);

    /* These must not fail because enough space was preallocated */
    status = ntg_char_vec_pushb_many(text_vec, text, len);
    if(status) assert(0);
    status = ntg_char_vec_pushb(text_vec, '\0');
    if(status) assert(0);

    /* Save space if needed */
    ntg_char_vec_shrink(text_vec);

    ntg_widget_mark_dirty(ntg_wgt(text_wgt),
    NTG_WIDGET_DIRTY_PREPARE | NTG_WIDGET_DIRTY_FULL);

    return 0;
}

int ntg_text_wgt_set_text_cstr(ntg_text_wgt* text_wgt, const char* text)
{
    if(!text_wgt || !text)
        return NTG_ERR_INV_ARG;

    return ntg_text_wgt_set_text(text_wgt, text, strlen(text));
}

int ntg_text_wgt_insert_text(ntg_text_wgt* text_wgt, const char* text, size_t len, size_t pos)
{
    if(!text_wgt) return NTG_ERR_INV_ARG;
    if(!text && len) return NTG_ERR_INV_ARG;

    if(!text || !len) return 0;

    struct ntg_char_vec* text_vec = &text_wgt->priv.utf8_text;
    struct ntg_str_view curr_text = ntg_text_wgt_get_text(text_wgt);

    if(pos > curr_text.len) return NTG_ERR_INV_ARG;

    if((curr_text.len + len) > NTG_TEXT_WGT_TEXT_MAX)
        return NTG_ERR_NO_CAP;

    int status;

    /* Make sure UTF-8 unit is not interrupted */

    if(uc_utf8_unit_len(curr_text.data[pos]) == SIZE_MAX)
        return NTG_ERR_BAD_UTF8;

    status = uc_utf8_to_utf32((const uint8_t*)text, len, NULL, SIZE_MAX, 0, NULL);
    switch(status)
    {
        case 0: break;
        case UC_ERR_INV_SIZE:
        case UC_ERR_OVERLONG:
        case UC_ERR_SURROGATE:
        case UC_ERR_INV_CP:
        case UC_ERR_INV_SB:
        case UC_ERR_INV_CB:
            return NTG_ERR_BAD_UTF8;
        default:
            return NTG_ERR_UNEXPECTED;
    }

    status = ntg_char_vec_ins_many(text_vec, text, len, pos);
    switch(status)
    {
        case 0: break;
        case GENC_ERR_ALLOC_FAIL:
            return NTG_ERR_ALLOC_FAIL;
        default:
            return NTG_ERR_UNEXPECTED;
    }

    ntg_widget_mark_dirty(ntg_wgt(text_wgt),
    NTG_WIDGET_DIRTY_PREPARE | NTG_WIDGET_DIRTY_FULL);

    return 0;

}

int ntg_text_wgt_insert_text_cstr(ntg_text_wgt* text_wgt, const char* text, size_t pos)
{
    if(!text_wgt || !text)
        return NTG_ERR_INV_ARG;

    return ntg_text_wgt_insert_text(text_wgt, text, strlen(text), pos);
}

int ntg_text_wgt_rm_text(ntg_text_wgt* text_wgt, size_t pos, size_t len_utf8)
{
    if(!text_wgt)
        return NTG_ERR_INV_ARG;

    struct ntg_char_vec* text_vec = &text_wgt->priv.utf8_text;
    struct ntg_str_view curr_text = ntg_text_wgt_get_text(text_wgt);

    if((pos + len_utf8) > curr_text.len)
        return NTG_ERR_OUT_OF_BOUNDS;

    if(len_utf8 == 0) return 0;

    int status;
    
    status = uc_utf8_to_utf32((const uint8_t*) curr_text.data + pos, len_utf8, NULL, 0, 0, NULL);
    if(status) return NTG_ERR_BAD_UTF8;

    /* UTF8 representation with length `len_utf8` starting at `pos` is valid */

    status = ntg_char_vec_rm_at_many_shrink(text_vec, pos, len_utf8);
    if(status) return NTG_ERR_UNEXPECTED;

    ntg_widget_mark_dirty(ntg_wgt(text_wgt),
    NTG_WIDGET_DIRTY_PREPARE | NTG_WIDGET_DIRTY_FULL);

    return 0;
}

int ntg_text_wgt_replace_text(
        ntg_text_wgt* text_wgt,
        size_t rm_pos, size_t rm_len_utf8,
        const char* text, size_t len)
{
    if(!text_wgt) return NTG_ERR_INV_ARG;
    if(!text && len) return NTG_ERR_INV_ARG;
    
    if(len == 0)
        text = "";

    struct ntg_char_vec* text_vec = &text_wgt->priv.utf8_text;
    struct ntg_str_view curr_text = ntg_text_wgt_get_text(text_wgt);

    if((rm_pos + rm_len_utf8) > curr_text.len)
        return NTG_ERR_OUT_OF_BOUNDS;

    if((curr_text.len - rm_len_utf8 + len) > NTG_TEXT_WGT_TEXT_MAX)
        return NTG_ERR_NO_CAP;

    int status;

    /* Validate replacing text */

    status = uc_utf8_to_utf32((const uint8_t*) text, len, NULL, 0, 0, NULL);
    if(status) return NTG_ERR_BAD_UTF8;
    
    /* Validate replaced text */

    status = uc_utf8_to_utf32((const uint8_t*) curr_text.data + rm_pos, rm_len_utf8, NULL, 0, 0, NULL);
    if(status) return NTG_ERR_BAD_UTF8;

    /* Make sure UTF-8 unit is not interrupted */

    if(uc_utf8_unit_len(curr_text.data[rm_pos]) == SIZE_MAX)
        return NTG_ERR_BAD_UTF8;

    /* If expanding, preallocate enough space. This is done because a late
     * allocation fail can't be repaired due to changing char_vec buffer data. */

    size_t diff = ntg_sub2_size(len, rm_len_utf8);
    if(diff)
    {
        if(text_vec->cap < (text_vec->size + diff))
        {
            status = ntg_char_vec_prealloc(text_vec, (text_vec->size + diff) - text_vec->cap);
            switch(status)
            {
                case 0:
                    break;
                case GENC_ERR_ALLOC_FAIL:
                    return NTG_ERR_ALLOC_FAIL;
                default:
                    return NTG_ERR_UNEXPECTED;
            }
        }
    }

    if(rm_len_utf8 > 0)
    {
        status = ntg_char_vec_rm_at_many(text_vec, rm_pos, rm_len_utf8);
        if(status) return NTG_ERR_UNEXPECTED;
    }

    if(len)
    {
        status = ntg_char_vec_ins_many(text_vec, text, len, rm_pos);
        if(status) return NTG_ERR_UNEXPECTED;
    }

    ntg_widget_mark_dirty(ntg_wgt(text_wgt),
    NTG_WIDGET_DIRTY_PREPARE | NTG_WIDGET_DIRTY_FULL);

    return 0;
}

/* ------------------------------------------------------ */
/* SCROLL */
/* ------------------------------------------------------ */

int ntg_text_wgt_set_scroll(ntg_text_wgt* text_wgt, ntg_xy scroll)
{
    if(!text_wgt) return NTG_ERR_INV_ARG;

    text_wgt->ro.scroll = scroll;

    text_wgt->ro.scroll = calculate_effective_scroll(text_wgt);

    ntg_widget_mark_dirty(ntg_wgt(text_wgt), NTG_WIDGET_DIRTY_DRAW);

    return 0;
}

int ntg_text_wgt_scroll(ntg_text_wgt* text_wgt, ntg_dxy scroll_diff)
{
    if(!text_wgt) return NTG_ERR_INV_ARG;
    if((scroll_diff.ro.x == 0) && (scroll_diff.ro.y == 0))
        return 0;

    ntg_dxy curr_scroll_dxy = ntg_dxy_from_xy(text_wgt->ro.scroll);

    ntg_dxy scroll_dxy = ntg_dxy_add(curr_scroll_dxy, scroll_diff);

    ntg_xy scroll = ntg_xy_from_dxy(scroll_dxy);

    ntg_text_wgt_set_scroll(text_wgt, scroll);

    return 0;
}

/* ------------------------------------------------------ */
/* INHERIT */
/* ------------------------------------------------------ */

int ntg_text_wgt_init_inherit(
        ntg_text_wgt* text_wgt,
        const struct ntg_text_wgt_vtable* vtable,
        const ntg_type* type,
        struct ntg_widget_layout_dt* layout_dt)
{
    if(!text_wgt || !type || !vtable)
        return NTG_ERR_INV_ARG;

    if(!ntg_type_instanceof(type, &NTG_TYPE_TEXT_WGT))
        return NTG_ERR_BAD_TYPE;

    int status = ntg_widget_init_inherit(ntg_wgt(text_wgt), &vtable->base, type, layout_dt);
    NTG_POST_INHERIT_CHECK_VTABLE(status);

    ntg_object_zero(text_wgt);

    status = ntg_text_wgt_set_text_cstr(text_wgt, "");
    if(status != 0)
    {
        ntg_widget_deinit((ntg_widget*)text_wgt);
        return status;
    }

    return 0;
}

int ntg_text_wgt_deinit(ntg_text_wgt* text_wgt)
{
    if(!text_wgt) return NTG_ERR_INV_ARG;

    ntg_char_vec_deinit(&text_wgt->priv.utf8_text);

    ntg_object_zero(text_wgt);

    ntg_widget_deinit((ntg_widget*)text_wgt);

    return 0;
}

/* ------------------------------------------------------ */
/* IMPLEMENT */
/* ------------------------------------------------------ */

const struct ntg_text_wgt_vtable NTG_TEXT_WGT_VTABLE = {
    .base = {
        .base = {
            .deinit_fn = ntg_text_wgt_deinit_fn
        },
        .measure_fn = ntg_text_wgt_measure_fn,
        .focus_fn = ntg_text_wgt_focus_fn,
        .unfocus_fn = ntg_text_wgt_unfocus_fn,
        .draw_fn = ntg_text_wgt_draw_fn,
        .layout_prepare_fn = ntg_text_wgt_layout_prepare_fn,
        .resize_cont_fn = ntg_text_wgt_cont_resize_fn
    }
};

void ntg_text_wgt_deinit_fn(ntg_object* _text_wgt)
{
    ntg_text_wgt_deinit((ntg_text_wgt*)_text_wgt);
}

int ntg_text_wgt_layout_prepare_fn(
        ntg_widget* widget, 
        struct ntg_widget_layout_dt* layout_dt,
        sarena* arena)
{
    (void)layout_dt;
    (void)widget;
    (void)arena;

    return 0;
}

int ntg_text_wgt_measure_fn(
        const ntg_widget* _text_wgt,
        struct ntg_widget_layout_dt* layout_dt,
        enum ntg_orient orient,
        sarena* arena,
        uint32_t* relayout,
        struct ntg_widget_measure* out_measure)
{
    (void)layout_dt;
    (void)relayout;
    (void)arena;

    if(!_text_wgt || !out_measure)
        return NTG_ERR_INV_ARG;

    (*out_measure) = (struct ntg_widget_measure) {0};

    const ntg_text_wgt* text_wgt = (const ntg_text_wgt*)_text_wgt;

    int status;

    size_t indent = text_wgt->ro.opts.indent;
    enum ntg_orient text_orient = text_wgt->ro.opts.orient;
    size_t for_size = ntg_widget_get_for_size_cont(_text_wgt, orient);
    struct ntg_str_view text = ntg_text_wgt_get_text(text_wgt);

    switch(text_wgt->ro.opts.wrap)
    {
        case NTG_TEXT_WRAP_NONE:
            status = measure_no_wrap(
                text.data, text.len,
                indent, text_orient, orient,
                for_size,
                out_measure);
            break;

        case NTG_TEXT_WRAP_CHAR:
            status = measure_char_wrap(
                text.data, text.len,
                indent, text_orient, orient,
                for_size,
                out_measure);
            break;

        case NTG_TEXT_WRAP_WORD:
            status = measure_word_wrap(
                text.data, text.len,
                indent, text_orient, orient,
                for_size,
                out_measure);
            break;

        default:
            return NTG_ERR_UNEXPECTED;
    }

    switch(status)
    {
        case 0:
            return 0;
        default:
            return NTG_ERR_UNEXPECTED;
    }
}

int ntg_text_wgt_draw_fn(
        const ntg_widget* _text_wgt,
        struct ntg_widget_layout_dt* layout_dt,
        ntg_widget_tmp_draw* out_drawing,
        sarena* arena)
{
    (void)layout_dt;
    ntg_xy cont_size = ntg_widget_get_size_cont(_text_wgt);
    if(ntg_xy_is_zero_any(cont_size)) return 0;

    int status;

    const ntg_text_wgt* text_wgt = (const ntg_text_wgt*)_text_wgt;
    struct ntg_str_view text = ntg_text_wgt_get_text(text_wgt);

    ntg_xy cont_nat_size = ntg_widget_get_nat_size_cont(_text_wgt);

    enum ntg_orient orient = text_wgt->ro.opts.orient;
    enum ntg_text_wrap wrap = text_wgt->ro.opts.wrap;
    size_t indent = text_wgt->ro.opts.indent;
    enum ntg_text_line_mode line_mode = text_wgt->ro.opts.line_mode;
    enum ntg_align prim_align = text_wgt->ro.opts.prim_align;
    struct nt_gfx gfx = text_wgt->ro.opts.gfx;

    /* Determine full size */

    ntg_xy full_size;

    if(wrap == NTG_TEXT_WRAP_NONE)
    {
        /*
        full_size = ntg_xy(
            _max2_size(cont_nat_size.ro.x, cont_size.ro.x),
            _max2_size(cont_nat_size.ro.y, cont_size.ro.y));
        */
        full_size = ntg_xy_new(cont_nat_size.ro.x, cont_nat_size.ro.y);
    }
    else
    {
        if(orient == NTG_ORIENT_H)
            full_size = ntg_xy_new(cont_size.ro.x, cont_nat_size.ro.y);
        else
            full_size = ntg_xy_new(cont_nat_size.ro.x, cont_size.ro.y);
    }

    if(ntg_xy_is_zero_any(full_size)) return 0;

    ntg_xy full_size_adj =
        (orient == NTG_ORIENT_H) ?
        full_size :
        ntg_xy_transpose(full_size);

    size_t i, j, k, m;
    size_t full_size_prod = full_size_adj.ro.x * full_size_adj.ro.y;
    uint32_t* full_buff = sarena_malloc(arena, sizeof(uint32_t) * full_size_prod);
    if(!full_buff) return NTG_ERR_ALLOC_FAIL;

    for(i = 0; i < full_size_prod; i++) full_buff[i] = 0;

    size_t capped_indent = ntg_min2_size(indent, ntg_sub2_size(full_size_adj.ro.x, 1));
    
    size_t cont_i = 0, cont_j = 0;
    
    size_t it_row_align_indent, it_row_effective_indent;
    
    size_t it_idx;
    
    size_t it_wrow_cont_space, it_wrow_extra_space,
           it_wrow_space_count, it_wrow_space_counter;

    struct ntg_str_view row_utf8 = {0};

    uint32_t* row_utf32;
    size_t row_utf32_len = 0;

    bool is_first_true_row = true;
    bool is_last_true_row;

    // TODO: fix indent in iterataor, and is_first/last_true_row variable
        
    while((row_utf8 = ntg_text_wrap_next_row(text, row_utf8, wrap, full_size_adj.ro.x, &row_utf32_len)).data)
    {
        if(cont_i >= full_size_adj.ro.y) break;

        if(row_utf32_len == 0)
            continue;

        if(line_mode == NTG_TEXT_LINE_ALIGN)
        {
            it_row_align_indent = ntg_align_offset_size(
                    full_size_adj.ro.x,
                    row_utf32_len,
                    prim_align);
        }
        else
            it_row_align_indent = 0;

        it_row_effective_indent = is_first_true_row ?
            ntg_max2_size(capped_indent, it_row_align_indent) :
            it_row_align_indent;
        cont_j = it_row_effective_indent;

        /* Convert to UTF-32 */

        // TODO: dont allocate for each row
        row_utf32 = sarena_malloc(arena, sizeof(uint32_t) * row_utf32_len);
        if(!row_utf32) return NTG_ERR_ALLOC_FAIL;

        status = uc_utf8_to_utf32((uint8_t*)row_utf8.data, row_utf8.len, row_utf32, row_utf32_len, 0, NULL);
        if(status) return NTG_ERR_BAD_UTF8;

        it_wrow_space_counter = 0;
        it_wrow_space_count = ntg_str32_count(row_utf32, row_utf32_len, ' ');
        it_wrow_cont_space = row_utf32_len + it_row_effective_indent;
        it_wrow_extra_space = ntg_sub2_size(full_size_adj.ro.x, it_wrow_cont_space);

        is_last_true_row = (ntg_text_wrap_next_row(text, row_utf8, wrap, full_size_adj.ro.x, NULL).data == NULL);

        for(k = 0; k < row_utf32_len; k++)
        {
            if(row_utf32[k] == ' ')
            {
                if((!is_last_true_row) && (line_mode == NTG_TEXT_LINE_JUSTIFY))
                {
                    size_t space_justified_count = (it_wrow_extra_space / it_wrow_space_count) +
                        (it_wrow_space_counter < (it_wrow_extra_space % it_wrow_space_count));

                    for(m = 0; m < space_justified_count; m++)
                    {
                        it_idx = (full_size_adj.ro.x * cont_i) + (cont_j + m);
                        full_buff[it_idx] = ' ';
                    }
                    cont_j += space_justified_count;
                }
                it_wrow_space_counter++;
            }
            if(cont_j >= full_size_adj.ro.x) break; 

            it_idx = (full_size_adj.ro.x * cont_i) + cont_j;

            if(it_idx >= full_size_prod)
                continue;

            full_buff[it_idx] = row_utf32[k];

            cont_j++;
        }

        cont_i++;

        is_first_true_row = false;
    }

    /* Viewport size is content size */

    ntg_xy scroll = calculate_effective_scroll(text_wgt);

    ntg_xy scroll_adj = 
        (orient == NTG_ORIENT_H) ?
        scroll :
        ntg_xy_transpose(scroll);

    ntg_xy src_xy;
    ntg_xy dst_xy;
    struct ntg_cell it_cell;
    uint32_t it_cont;

    // TODO: fix transposition???
    for(i = 0; i < cont_size.ro.y; i++)
    {
        for(j = 0; j < cont_size.ro.x; j++)
        {
            src_xy = ntg_xy_new(scroll_adj.ro.x + j, scroll_adj.ro.y + i);

            if((src_xy.ro.x < full_size_adj.ro.x) && (src_xy.ro.y < full_size_adj.ro.y))
            {
                it_cont = full_buff[full_size_adj.ro.x * src_xy.ro.y + src_xy.ro.x];

                /* Determine cell based on content, gfx, bg mode */

                if(it_cont != 0)
                {
                    it_cell = ntg_cell_new_full(it_cont, gfx);
                }
                else
                    it_cell = ntg_cell_new_bg_gfx(gfx);
            }
            else /* Viewport bigger than content area */
                it_cell = ntg_cell_new_bg_gfx(gfx);

            dst_xy = (orient == NTG_ORIENT_H) ? ntg_xy_new(j, i) : ntg_xy_new(i, j);

            ntg_widget_tmp_draw_set(out_drawing, it_cell, dst_xy);
        }
    }

    if(ntg_txt_vtbl(text_wgt) && ntg_txt_vtbl(text_wgt)->post_draw_fn)
        ntg_txt_vtbl(text_wgt)->post_draw_fn(text_wgt, out_drawing, arena);

    return 0;
}

void ntg_text_wgt_cont_resize_fn(ntg_widget* widget, sarena* arena)
{
    (void)arena;

    ntg_text_wgt* text_wgt = ntg_txt(widget);

    text_wgt->ro.scroll = calculate_effective_scroll(text_wgt);
}

void ntg_text_wgt_focus_fn(ntg_widget* _text_wgt)
{
    (void)_text_wgt;
}

void ntg_text_wgt_unfocus_fn(ntg_widget* _text_wgt)
{
    (void)_text_wgt;
}

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* STATIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

static int
measure_no_wrap(
        const char* text, size_t len,
        size_t indent,
        enum ntg_orient text_orient,
        enum ntg_orient orient,
        size_t for_size,
        struct ntg_widget_measure* out_measure)
{
    (void)for_size;

    (*out_measure) = NTG_WIDGET_MEASURE_ZERO;

    if((!text) || (text && !len)) return NTG_ERR_INV_ARG;

    size_t max_row_len_utf32 = 0, row_count = 0;

    struct ntg_str_view row_utf8 = {0};
    struct ntg_str_view text_view = { .data = text, .len = len };
    size_t row_len_utf32;
    while((row_utf8 = next_row_no_wrap(text_view, row_utf8, NTG_SIZE_MAX, &row_len_utf32)).data)
    {
        row_count++;

        if(row_utf8.len == 0) continue;

        max_row_len_utf32 = ntg_max2_size(max_row_len_utf32, row_len_utf32 + indent);
    }

    if(text_orient == orient)
    {
        (*out_measure) = (struct ntg_widget_measure) {
            .min_size = ntg_max2_size(max_row_len_utf32, DEFAULT_SIZE),
            .nat_size = ntg_max2_size(max_row_len_utf32, DEFAULT_SIZE),
            .max_size = NTG_SIZE_MAX,
            .grow = 1
        };
    }
    else
    {
        (*out_measure) = (struct ntg_widget_measure) {
            .min_size = ntg_max2_size(row_count, DEFAULT_SIZE),
            .nat_size = ntg_max2_size(row_count, DEFAULT_SIZE),
            .max_size = NTG_SIZE_MAX,
            .grow = 1
        };
    }

    return 0;
}

static int
measure_char_wrap(
        const char* text, size_t len,
        size_t indent,
        enum ntg_orient text_orient,
        enum ntg_orient orient,
        size_t for_size,
        struct ntg_widget_measure* out_measure)
{
    (*out_measure) = NTG_WIDGET_MEASURE_ZERO;

    if((!text) || (text && !len)) return NTG_ERR_INV_ARG;

    struct ntg_str_view row_utf8 = {0};
    struct ntg_str_view text_view = { .data = text, .len = len };

    if(text_orient == orient)
    {
        size_t max_row_len_utf32 = 0;

        size_t row_len_utf32;
        while((row_utf8 = next_row_no_wrap(text_view, row_utf8, NTG_SIZE_MAX, &row_len_utf32)).data)
        {
            if(row_utf8.len == 0) continue;

            max_row_len_utf32 = ntg_max2_size(max_row_len_utf32, row_len_utf32 + indent);
        }

        (*out_measure) = (struct ntg_widget_measure) {
            .min_size = DEFAULT_SIZE,
            .nat_size = ntg_max2_size(max_row_len_utf32, DEFAULT_SIZE),
            .max_size = NTG_SIZE_MAX,
            .grow = 1
        };
    }
    else
    {
        size_t wrap_row_counter = 0;

        while((row_utf8 = next_row_char_wrap(text_view, row_utf8, for_size, NULL)).data)
            wrap_row_counter++;

        (*out_measure) = (struct ntg_widget_measure) {
            .min_size = ntg_max2_size(wrap_row_counter, DEFAULT_SIZE),
            .nat_size = ntg_max2_size(wrap_row_counter, DEFAULT_SIZE),
            .max_size = NTG_SIZE_MAX,
            .grow = 1
        };
    }

    return 0;
}

static int
measure_word_wrap(
        const char* text, size_t len,
        size_t indent,
        enum ntg_orient text_orient,
        enum ntg_orient orient,
        size_t for_size,
        struct ntg_widget_measure* out_measure)
{
    (*out_measure) = NTG_WIDGET_MEASURE_ZERO;

    if((!text) || (text && !len)) return NTG_ERR_INV_ARG;

    struct ntg_str_view row_utf8 = {0};
    struct ntg_str_view text_view = { .data = text, .len = len };

    if(text_orient == orient)
    {
        size_t utf8_unit_len;
        size_t row_offset = 0;

        size_t curr_word_len_utf32, curr_row_len_utf32;
        size_t max_word_len_utf32 = 0, max_row_len_utf32 = 0;
        bool row_first_word;

        size_t row_len_utf32;
        while((row_utf8 = next_row_no_wrap(text_view, row_utf8, NTG_SIZE_MAX, &row_len_utf32)).data)
        {
            if(row_utf8.len == 0) continue;

            row_offset = 0;

            curr_word_len_utf32 = 0;
            curr_row_len_utf32 = 0;
            row_first_word = true;

            while(true)
            {
                if(row_offset >= row_utf8.len)
                    break;

                if(row_utf8.data[row_offset] == ' ')
                {
                    max_word_len_utf32 = ntg_max2_size(
                            max_word_len_utf32,
                            curr_word_len_utf32 + (row_first_word ? indent : 0));

                    curr_word_len_utf32 = 0;

                    row_first_word = false;
                }
                else
                {
                    curr_word_len_utf32++;
                }

                /* Update len vars */

                curr_row_len_utf32++;

                utf8_unit_len = uc_utf8_unit_len(row_utf8.data[row_offset]);
                if((utf8_unit_len == SIZE_MAX) || (row_offset + utf8_unit_len > row_utf8.len))
                    return NTG_ERR_BAD_UTF8; /* Bad UTF-8 */

                row_offset += utf8_unit_len;
            }

            /* Check last word */
            max_word_len_utf32 = ntg_max2_size(
                    max_word_len_utf32,
                    curr_word_len_utf32 + (row_first_word ? indent : 0));
            curr_word_len_utf32 = 0;

            max_row_len_utf32 = ntg_max2_size(max_row_len_utf32, curr_row_len_utf32 + indent);
        }

        (*out_measure) = (struct ntg_widget_measure) {
            .min_size = ntg_max2_size(max_word_len_utf32, DEFAULT_SIZE),
            .nat_size = ntg_max2_size(max_row_len_utf32, DEFAULT_SIZE),
            .max_size = NTG_SIZE_MAX,
            .grow = 1
        };
    }
    else
    {
        size_t wrap_row_counter = 0;

        while((row_utf8 = next_row_word_wrap(text_view, row_utf8, for_size, NULL)).data)
        {
            wrap_row_counter++;
        }

        (*out_measure) = (struct ntg_widget_measure) {
            .min_size = ntg_max2_size(wrap_row_counter, DEFAULT_SIZE),
            .nat_size = ntg_max2_size(wrap_row_counter, DEFAULT_SIZE),
            .max_size = NTG_SIZE_MAX,
            .grow = 1
        };
    }

    return 0;
}

// static int get_wrows_nowrap(
//         const struct ntg_str32_view row,
//         size_t for_size,
//         struct ntg_str32_view** out_wrows,
//         sarena* arena,
//         size_t* out_count)
// {
//     if(!out_wrows || !out_count)
//         return NTG_ERR_INV_ARG;
// 
//     *out_wrows = NULL;
//     *out_count = 0;
//     if(for_size == 0)
//         return 0;
// 
//     struct ntg_str32_view* wrows = sarena_malloc(
//             arena, sizeof(struct ntg_str32_view));
//     if(!wrows)
//         return NTG_ERR_ALLOC_FAIL;
// 
//     wrows[0] = (struct ntg_str32_view) {
//         .data = row.data,
//         .len = ((row.len == 0) || !row.data) ? 0 : ntg_min2_size(for_size, row.len)
//     };
// 
//     *out_wrows = wrows;
//     *out_count = 1;
//     return 0;
// }

// 
// static int get_wrows_char_wrap(
//         const struct ntg_str32_view row,
//         size_t for_size,
//         struct ntg_str32_view** out_wrows,
//         sarena* arena,
//         size_t* out_count)
// {
//     if(!out_wrows || !out_count)
//         return NTG_ERR_INV_ARG;
// 
//     *out_wrows = NULL;
//     *out_count = 0;
//     if(for_size == 0)
//         return 0;
// 
//     if((row.len == 0) || !row.data)
//         return get_wrows_nowrap(row, for_size, out_wrows, arena, out_count);
// 
//     size_t wrow_count = (row.len + for_size - 1) / for_size;
//     struct ntg_str32_view* wrows = sarena_malloc(
//             arena, wrow_count * sizeof(struct ntg_str32_view));
//     if(!wrows)
//         return NTG_ERR_ALLOC_FAIL;
// 
//     size_t i;
//     size_t it_start = 0, it_end;
//     for(i = 0; i < wrow_count; i++)
//     {
//         it_end = it_start + ntg_min2_size(for_size, row.len - it_start);
//         wrows[i] = (struct ntg_str32_view) {
//             .data = &(row.data[it_start]),
//             .len = it_end - it_start
//         };
//         it_start = it_end;
//     }
// 
//     *out_wrows = wrows;
//     *out_count = wrow_count;
//     return 0;
// }
// 
// static int get_wrows_word_wrap(
//         const struct ntg_str32_view row,
//         size_t for_size,
//         size_t first_row_indent,
//         struct ntg_str32_view** out_wrows,
//         sarena* arena,
//         size_t* out_count)
// {
//     if(!out_wrows || !out_count)
//         return NTG_ERR_INV_ARG;
// 
//     *out_wrows = NULL;
//     *out_count = 0;
//     if(for_size == 0)
//         return 0;
// 
//     if((row.len == 0) || !row.data)
//         return get_wrows_nowrap(row, for_size, out_wrows, arena, out_count);
// 
//     size_t word_count = ntg_str32_count(row.data, row.len, ' ') + 1;
//     struct ntg_str32_view* words = sarena_malloc(arena,
//             word_count * sizeof(struct ntg_str32_view));
//     if(!words)
//         return NTG_ERR_ALLOC_FAIL;
//     ntg_str32_split(row.data, row.len, ' ', words, word_count);
// 
//     struct ntg_str32_view* wrows = sarena_malloc(arena,
//             word_count * sizeof(struct ntg_str32_view));
//     if(!wrows)
//         return NTG_ERR_ALLOC_FAIL;
// 
//     struct ntg_str32_view it_word;
//     size_t it_row_len = first_row_indent;
//     size_t it_row_word_count = 0;
//     size_t wrow_counter = 0;
//     struct ntg_str32_view it_row_start_word = words[0];
//     struct ntg_str32_view it_row_end_word;
//     size_t effective_space;
//     bool last_word;
//     size_t i;
//     for(i = 0; i < word_count; i++)
//     {
//         effective_space = (it_row_word_count == 0) ? 0 : 1;
//         last_word = i == (word_count - 1);
//         it_word = words[i];
// 
//         /* Enough space for new word in row */
//         if((it_row_len + it_word.len + effective_space + !last_word) <= for_size)
//         {
//             it_row_len += effective_space + it_word.len;
//             it_row_word_count++;
// 
//             /* If last word, finish up */
//             if(last_word)
//             {
//                 it_row_end_word = words[i];
//                 wrows[wrow_counter] = (struct ntg_str32_view) {
//                     .data = it_row_start_word.data,
//                     .len = &(it_row_end_word.data[it_row_end_word.len]) -
//                         &(it_row_start_word.data[0])
//                 };
//                 wrow_counter++;
// 
//                 /* This is the last iteration anyway */
//                 // break;
//             }
//         }
//         else /* Not enough space for current word */
//         {
//             /* If we have words in current wrow, save that row. */
//             /* Account for the last space at the EOL by adding +1 */
//             if(it_row_word_count > 0)
//             {
//                 it_row_end_word = words[i - 1];
//                 wrows[wrow_counter] = (struct ntg_str32_view) {
//                     .data = it_row_start_word.data,
//                     .len = &(it_row_end_word.data[it_row_end_word.len]) -
//                         &(it_row_start_word.data[0]) + 1
//                 };
//                 it_row_start_word = words[i];
//                 wrow_counter++;
//             }
// 
//             /* Now we handle the word that couldn't fit in the last wrow. */
// 
//             /* It can fit in the new row */
//             if(it_word.len < for_size)
//             {
//                 it_row_len = it_word.len;
//                 it_row_word_count = 1;
// 
//                 if(last_word)
//                 {
//                     it_row_end_word = words[i];
//                     wrows[wrow_counter] = (struct ntg_str32_view) {
//                         .data = it_row_start_word.data,
//                         .len = &(it_row_end_word.data[it_row_end_word.len]) -
//                             &(it_row_start_word.data[0])
//                     };
//                     wrow_counter++;
//                 }
//             }
//             /* It can't fit in the new row, just show the part of the word that we can */
//             else
//             {
//                 it_row_end_word = words[i];
//                 wrows[wrow_counter] = (struct ntg_str32_view) {
//                     .data = it_row_start_word.data,
//                     .len = &(it_row_end_word.data[for_size]) -
//                         &(it_row_start_word.data[0])
//                 };
// 
//                 if(i < (word_count - 1))
//                     it_row_start_word = words[i + 1];
//                 wrow_counter++;
//                 it_row_len = 0;
//                 it_row_word_count = 0;
//             }
//         }
//     }
// 
//     *out_wrows = wrows;
//     *out_count = wrow_counter;
//     return 0;
// }

static ntg_xy calculate_effective_scroll(const ntg_text_wgt* text_wgt)
{
    ntg_xy opts_scroll = text_wgt->ro.scroll;
    ntg_xy cont_size = ntg_widget_get_size_cont(ntg_wgt(text_wgt));
    ntg_xy cont_nat_size = ntg_widget_get_nat_size_cont(ntg_wgt(text_wgt));
    ntg_xy full_size;

    if(text_wgt->ro.opts.wrap == NTG_TEXT_WRAP_NONE)
    {
        full_size = ntg_xy_new(cont_nat_size.ro.x, cont_nat_size.ro.y);
    }
    else
    {
        if(text_wgt->ro.opts.orient == NTG_ORIENT_H)
            full_size = ntg_xy_new(cont_size.ro.x, cont_nat_size.ro.y);
        else
            full_size = ntg_xy_new(cont_nat_size.ro.x, cont_size.ro.y);
    }

    ntg_xy scroll = ntg_xy_new(
        ntg_min2_size(opts_scroll.ro.x, ntg_sub2_size(full_size.ro.x, cont_size.ro.x)),
        ntg_min2_size(opts_scroll.ro.y, ntg_sub2_size(full_size.ro.y, cont_size.ro.y))
    );

    if(text_wgt->ro.opts.wrap != NTG_TEXT_WRAP_NONE)
        scroll = ntg_xy_set(scroll, 0, text_wgt->ro.opts.orient);

    return scroll;
}

static void update_widget_bg(ntg_text_wgt* text_wgt)
{
    if(!text_wgt) return;

    ntg_widget_set_base_bg(ntg_wgt(text_wgt), ntg_cell_new_bg_gfx(text_wgt->ro.opts.gfx));
}

// static const char*
// get_next_row_no_wrap(
//         const char* text,
//         size_t len,
//         const char* curr_row,
//         size_t curr_row_len,
//         size_t* out_len)
// {
//     if(!text || !out_len)
//     {
//         ntg_set_out(out_len, 0);
//         return NULL;
//     }
// 
//     const char* newline;
//     size_t len_tmp;
// 
//     if(!curr_row)
//     {
//         newline = memchr(text, '\n', len);
// 
//         /* Calculate length */
// 
//         len_tmp = (newline ? (newline - text) : len);
//         ntg_set_out(out_len, len_tmp);
// 
//         return text;
//     }
//     else
//     {
//         if((curr_row + curr_row_len) < (text + len))
//         {
//             const char* new_row = curr_row + curr_row_len + 1;
//             newline = memchr(new_row, '\n', len - (new_row - text));
// 
//             /* Calculate length */
// 
//             len_tmp = (newline ? (newline - new_row) : (len - (new_row - text)));
//             ntg_set_out(out_len, len_tmp);
// 
//             return new_row;
//         }
//         else /* no more rows */
//         {
//             ntg_set_out(out_len, 0);
//             return NULL;
//         }
//     }
// }
// 
// static const char*
// get_next_row_char_wrap(
//         const char* text,
//         size_t len,
//         const char* curr_row,
//         size_t curr_row_len,
//         size_t for_size,
//         size_t* out_len,
//         bool* out_wrapped)
// {
//     if(!text || !out_len)
//     {
//         ntg_set_out(out_len, 0);
//         ntg_set_out(out_wrapped, 0);
//         return NULL;
//     }
// 
//     const char* newline;
//     size_t scan_len;
//     size_t len_tmp;
//     bool wrapped_tmp;
// 
//     if(!curr_row)
//     {
//         /* Find newline character */
// 
//         scan_len = ntg_min2_size(for_size, len);
//         newline = memchr(text, '\n', scan_len);
// 
//         /* Calculate length, wrapped */
// 
//         if(newline)
//         {
//             len_tmp = (newline - text);
//             wrapped_tmp = false;
//         }
//         else
//         {
//             len_tmp = len;
//             wrapped_tmp = (scan_len < len);
//         }
//         len_tmp = ntg_min2_size(len_tmp, for_size);
// 
//         /* Set out params and return */
// 
//         ntg_set_out(out_len, len_tmp);
//         ntg_set_out(out_wrapped, wrapped_tmp);
// 
//         return text;
//     }
//     else
//     {
//         if((curr_row + curr_row_len) < (text + len))
//         {
//             /* Find newline character */
//             /* If the current row wrapped around, there is no \n to skip */
// 
//             int skip_newline = (curr_row[curr_row_len] == '\n');
//             const char* new_row = curr_row + curr_row_len + skip_newline;
// 
//             scan_len = ntg_min2_size(for_size, len - (new_row - text));
//             newline = memchr(new_row, '\n', scan_len);
// 
//             /* Calculate length, wrapped */
// 
//             if(newline)
//             {
//                 len_tmp = (newline - new_row);
//                 wrapped_tmp = false;
//             }
//             else
//             {
//                 len_tmp = (len - (new_row - text));
//                 wrapped_tmp = (scan_len < (size_t)((text + len) - new_row));
//             }
//             len_tmp = ntg_min2_size(len_tmp, for_size);
// 
//             /* Set out params and return */
// 
//             ntg_set_out(out_len, len_tmp);
//             ntg_set_out(out_wrapped, wrapped_tmp);
// 
//             return new_row;
//         }
//         else /* no more rows */
//         {
//             ntg_set_out(out_len, 0);
//             ntg_set_out(out_wrapped, 0);
// 
//             return NULL;
//         }
//     }
// }

static struct ntg_str_view
next_row_no_wrap(
        struct ntg_str_view text,
        struct ntg_str_view curr_row,
        size_t max_len_utf32,
        size_t* out_len_utf32)
{
    ntg_set_out(out_len_utf32, 0);

    if(!text.data || !text.len)
        return (struct ntg_str_view) {0};

    const char* scan_start;
    size_t max_len_utf8;

    if(curr_row.data)
    {
        /* Check if end of string */
        if((curr_row.data + curr_row.len) == (text.data + text.len))
            return (struct ntg_str_view) {0};

        /* In NO_WRAP mode, we always start the next row after '\n'.
         * We avoid addition (curr_row.data + curr_row.len + 1) because
         * the last row may have been cut off by max_len_utf32 */
        
        const char* curr_row_end = (curr_row.data + curr_row.len);
        const char* newline = memchr(
                curr_row.data + curr_row.len,
                '\n',
                text.len - (curr_row_end - text.data));

        if(newline)
        {
            const char* new_row_start = newline + 1;
            max_len_utf8 = text.len - (new_row_start - text.data);
            scan_start = newline + 1;
        }
        else
            return (struct ntg_str_view) {0};
    }
    else
    {
        scan_start = text.data;
        max_len_utf8 = text.len;
    }

    char it_char;
    size_t it_utf8_unit_len;

    size_t len_utf8 = 0;
    size_t len_utf32 = 0;
    while(true)
    {
        /* End of text || truncate row || newline */
        if((len_utf8 >= max_len_utf8) || (len_utf32 >= max_len_utf32) ||
           (scan_start[len_utf8] == '\n'))
        {
            ntg_set_out(out_len_utf32, len_utf32);
            return (struct ntg_str_view) {
                .data = scan_start,
                .len = len_utf8
            };
        }

        it_char = scan_start[len_utf8];

        /* Calculate current UTF-8 unit length */
        it_utf8_unit_len = uc_utf8_unit_len((uint8_t)it_char);
        if(it_utf8_unit_len == SIZE_MAX) return (struct ntg_str_view) {0};

        len_utf8 += it_utf8_unit_len;
        len_utf32++;
    }
}

static struct ntg_str_view
next_row_char_wrap(
        struct ntg_str_view text,
        struct ntg_str_view curr_row,
        size_t max_len_utf32,
        size_t* out_len_utf32)
{
    ntg_set_out(out_len_utf32, 0);

    if(!text.data || !text.len || !max_len_utf32)
        return (struct ntg_str_view) {0};

    const char* scan_start;
    size_t max_len_utf8;

    if(curr_row.data)
    {
        /* Check if end of string */
        if((curr_row.data + curr_row.len) == (text.data + text.len))
            return (struct ntg_str_view) {0};

        int skip_newline = (curr_row.data[curr_row.len] == '\n');
        scan_start = curr_row.data + curr_row.len + skip_newline;

        max_len_utf8 = text.len - (scan_start - text.data);
    }
    else
    {
        scan_start = text.data;
        max_len_utf8 = text.len;
    }

    char it_char;
    size_t it_utf8_unit_len;

    size_t len_utf8 = 0;
    size_t len_utf32 = 0;
    while(true)
    {
        /* End of text || wrap row || newline */
        if((len_utf8 >= max_len_utf8) || (len_utf32 >= max_len_utf32) ||
           (scan_start[len_utf8] == '\n'))
        {
            ntg_set_out(out_len_utf32, len_utf32);
            return (struct ntg_str_view) {
                .data = scan_start,
                .len = len_utf8
            };
        }

        it_char = scan_start[len_utf8];

        /* Calculate current UTF-8 unit length */
        it_utf8_unit_len = uc_utf8_unit_len((uint8_t)it_char);
        if(it_utf8_unit_len == SIZE_MAX) return (struct ntg_str_view) {0};

        len_utf8 += it_utf8_unit_len;
        len_utf32++;
    }
}

// TODO: character wrap fallback
static struct ntg_str_view
next_row_word_wrap(
        struct ntg_str_view text,
        struct ntg_str_view curr_row,
        size_t max_len_utf32,
        size_t* out_len_utf32)
{
    ntg_set_out(out_len_utf32, 0);

    if(!text.data || !text.len || !max_len_utf32)
        return (struct ntg_str_view) {0};

    const char* scan_start;
    size_t max_len_utf8;

    if(curr_row.data)
    {
        /* Check if end of string */
        if((curr_row.data + curr_row.len) == (text.data + text.len))
            return (struct ntg_str_view) {0};

        int skip_newline = (curr_row.data[curr_row.len] == '\n');
        scan_start = curr_row.data + curr_row.len + skip_newline;

        max_len_utf8 = text.len - (scan_start - text.data);
    }
    else
    {
        scan_start = text.data;
        max_len_utf8 = text.len;
    }

    char it_char;
    size_t it_utf8_unit_len;

    size_t len_utf8 = 0;
    size_t len_utf32 = 0;

    size_t last_word_start_utf8 = 0, last_word_start_utf32 = 0;

    while(true)
    {
        /* End of text || newline */
        if((len_utf8 >= max_len_utf8) || (scan_start[len_utf8] == '\n'))
        {
            ntg_set_out(out_len_utf32, len_utf32);
            return (struct ntg_str_view) {
                .data = scan_start,
                .len = len_utf8
            };
        }
        /* Wrap row */
        if(len_utf32 >= max_len_utf32)
        {
            ntg_set_out(out_len_utf32, last_word_start_utf32);
            return (struct ntg_str_view) {
                .data = scan_start,
                .len = last_word_start_utf8
            };
        }

        it_char = scan_start[len_utf8];

        /* Calculate current UTF-8 unit length */
        it_utf8_unit_len = uc_utf8_unit_len((uint8_t)it_char);
        if(it_utf8_unit_len == SIZE_MAX) return (struct ntg_str_view) {0};

        if(it_char == ' ')
        {
            last_word_start_utf8 = len_utf8 + 1;
            last_word_start_utf32 = len_utf32 + 1;
        }

        len_utf8 += it_utf8_unit_len;
        len_utf32++;
    }
}

// static struct ntg_str_view
// next_row_word_wrap(
//         struct ntg_str_view text,
//         struct ntg_str_view curr_row,
//         size_t max_len_utf32,
//         size_t* out_len_utf32,
//         size_t* out_space_count,
//         size_t* out_max_word_len_utf32)
// {
//     ntg_set_out(out_len_utf32, 0);
//     ntg_set_out(out_space_count, 0);
//     ntg_set_out(out_max_word_len_utf32, 0);
// 
//     if(!text.data || !text.len)
//         return (struct ntg_str_view) {0};
// 
//     const char* scan_start;
//     size_t max_len_utf8;
// 
//     if(curr_row.data)
//     {
//         /* Check if end of string */
//         if((curr_row.data + curr_row.len) == (text.data + text.len))
//             return (struct ntg_str_view) {0};
// 
//         int skip_newline = (curr_row.data[curr_row.len] == '\n');
//         scan_start = curr_row.data + curr_row.len + skip_newline;
//     }
//     else
//     {
//         scan_start = text.data;
//         max_len_utf8 = text.len;
//     }
// 
//     char it_char;
//     size_t it_utf8_unit_len;
// 
//     size_t len_utf8 = 0;
//     size_t len_utf32 = 0;
// 
//     size_t last_word_start_utf8 = 0, last_word_start_utf32 = 0;
// 
//     size_t space_count = 0;
//     size_t max_word_len_utf32 = 0;
// 
//     while(true)
//     {
//         /* End of text || newline */
//         if((len_utf8 >= max_len_utf8) || (scan_start[len_utf8] == '\n'))
//         {
//             ntg_set_out(out_len_utf32, len_utf32);
//             ntg_set_out(out_space_count, space_count);
//             ntg_set_out(out_max_word_len_utf32, max_word_len_utf32);
//             return (struct ntg_str_view) {
//                 .data = scan_start,
//                 .len = len_utf8
//             };
//         }
//         /* Wrap row */
//         if(len_utf32 >= max_len_utf32)
//         {
//             ntg_set_out(out_len_utf32, last_word_start_utf32);
//             ntg_set_out(out_space_count, space_count);
//             ntg_set_out(out_max_word_len_utf32, max_word_len_utf32);
//             return (struct ntg_str_view) {
//                 .data = scan_start,
//                 .len = last_word_start_utf8
//             };
//         }
// 
//         it_char = scan_start[len_utf8];
// 
//         /* Calculate current UTF-8 unit length */
//         it_utf8_unit_len = uc_utf8_unit_len((uint8_t)it_char);
//         if(it_utf8_unit_len == SIZE_MAX) return (struct ntg_str_view) {0};
// 
//         if(it_char == ' ')
//         {
//             max_word_len_utf32 = ntg_max2_size(
//                     max_word_len_utf32,
//                     len_utf32 - last_word_start_utf32);
// 
//             last_word_start_utf8 = len_utf8 + 1;
//             last_word_start_utf32 = len_utf32 + 1;
//             
//             space_count++;
//         }
//         else
//         {
//             last_word_start_utf8 += it_utf8_unit_len;
//             last_word_start_utf32++;
//         }
// 
//         len_utf8 += it_utf8_unit_len;
//         len_utf32++;
//     }
// }
