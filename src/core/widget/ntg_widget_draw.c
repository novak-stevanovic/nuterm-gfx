#include "ntg.h"
#include <stdlib.h>
#include "shared/ntg_shared_internal.h"

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* PUBLIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

/* ------------------------------------------------------ */
/* INIT/DEINIT */
/* ------------------------------------------------------ */

int ntg_widget_draw_init(ntg_widget_draw* drawing)
{
    if(!drawing) return NTG_ERR_INV_ARG;

    (*drawing) = (ntg_widget_draw) {0};

    return 0;
}

int ntg_widget_draw_deinit(ntg_widget_draw* drawing)
{
    if(!drawing) return NTG_ERR_INV_ARG;

    ntg_cell_vec_deinit(&drawing->priv.cell_vec);

    (*drawing) = (ntg_widget_draw) {0};

    return 0;
}

/* ------------------------------------------------------ */
/* SIZE */
/* ------------------------------------------------------ */

int ntg_widget_draw_set_size(ntg_widget_draw* drawing, ntg_xy size)
{
    if(!drawing)
        return NTG_ERR_INV_ARG;

    if((size.ro.x > NTG_SIZE_MAX) || (size.ro.y > NTG_SIZE_MAX))
        return NTG_ERR_INV_ARG;

    int status;

    size_t new_size_prod = size.ro.x * size.ro.y; 
    size_t curr_size_prod = drawing->ro.size.ro.x * drawing->ro.size.ro.y;
    struct ntg_cell_vec* cell_vec = &(drawing->priv.cell_vec);

    size_t i;

    if(new_size_prod > curr_size_prod)
    {
        size_t diff = new_size_prod - curr_size_prod;

        for(i = 0; i < diff; i++)
        {
            status = ntg_cell_vec_pushb(cell_vec, NTG_CELL_ZERO);
            if(status)
            {
                ntg_cell_vec_popb_many(cell_vec, i);
                return NTG_ERR_ALLOC_FAIL;
            }
        }

        memset(cell_vec->data, 0, curr_size_prod * sizeof(struct ntg_cell));
    }
    else
    {
        size_t diff = curr_size_prod - new_size_prod;

        ntg_cell_vec_popb_many_shrink(cell_vec, diff);

        if(new_size_prod)
            memset(cell_vec->data, 0, new_size_prod * sizeof(struct ntg_cell));
    }

    drawing->ro.size = size;
    return 0;
}

/* ------------------------------------------------------ */
/* PLACEMENT */
/* ------------------------------------------------------ */

int ntg_widget_draw_place(
        const ntg_widget_draw* src_drawing,
        ntg_widget_draw* dest_drawing,
        ntg_xy dest_start_pos)
{
    if(!src_drawing || !dest_drawing || (src_drawing == dest_drawing))
        return NTG_ERR_INV_ARG;

    ntg_xy dest_size = dest_drawing->ro.size;
    ntg_xy src_size = src_drawing->ro.size;

    if(ntg_xy_is_zero_any(src_size)) return 0; 

    ntg_xy dest_end_pos = ntg_xy_add(dest_start_pos, src_size);

    if(!ntg_xy_is_lt(dest_start_pos, dest_end_pos))
        return NTG_ERR_OUT_OF_BOUNDS;
    if(!ntg_xy_is_le(dest_end_pos, dest_size))
        return NTG_ERR_OUT_OF_BOUNDS;

    size_t i, j;
    ntg_xy it_dest_pos, it_src_pos;
    struct ntg_cell it_src_cell;
    for(i = 0; i < src_size.ro.y; i++)
    {
        for(j = 0; j < src_size.ro.x; j++)
        {
            it_dest_pos = ntg_xy_add(dest_start_pos, ntg_xy_new(j, i));
            it_src_pos = ntg_xy_new(j, i);

            it_src_cell = ntg_widget_draw_get(src_drawing, it_src_pos);
            ntg_widget_draw_set(dest_drawing, it_src_cell, it_dest_pos);
        }
    }

    return 0;
}

/* ------------------------------------------------------ */

int ntg_widget_draw_place_(
        const ntg_widget_draw* src_drawing,
        ntg_stage_draw* dest_drawing,
        ntg_xy dest_start_pos)
{
    if(!src_drawing || !dest_drawing)
    {
        return NTG_ERR_INV_ARG;
    }

    ntg_xy dest_size = dest_drawing->ro.size;
    ntg_xy src_size = src_drawing->ro.size;

    if(ntg_xy_is_zero_any(src_size)) return 0; 

    ntg_xy dest_end_pos = ntg_xy_add(dest_start_pos, src_size);

    if(!ntg_xy_is_lt(dest_start_pos, dest_end_pos))
        return NTG_ERR_OUT_OF_BOUNDS;
    if(!ntg_xy_is_le(dest_end_pos, dest_size))
        return NTG_ERR_OUT_OF_BOUNDS;

    size_t i, j;
    ntg_xy it_dest_pos, it_src_pos;
    struct ntg_cell it_src_cell;
    struct ntg_cell it_base_cell;
    struct ntg_cell it_overwritten;
    for(i = 0; i < src_size.ro.y; i++)
    {
        for(j = 0; j < src_size.ro.x; j++)
        {
            it_dest_pos = ntg_xy_add(dest_start_pos, ntg_xy_new(j, i));
            it_src_pos = ntg_xy_new(j, i);

            it_src_cell = ntg_widget_draw_get(src_drawing, it_src_pos);
            it_base_cell = ntg_stage_draw_get(dest_drawing, it_dest_pos);
            it_overwritten = ntg_cell_overwrite(it_base_cell, it_src_cell);
            ntg_stage_draw_set(dest_drawing, it_overwritten, it_dest_pos);
        }
    }
    return 0;
}
