#ifdef RICHTER_PORT
/* rich_oam_emit.c - see rich_oam_emit.h. No includes beyond our own. */
#include "rich_oam_emit.h"

#define RICH_MAXCELLS 40
#define RICH_MAXMERGED 8

typedef struct {
    uint8_t is16;
    int16_t x, y;
    uint16_t tile[4]; /* atlas tile ids; valid where has[k] */
    uint8_t has[4];
    uint16_t slot;    /* tileBase-relative VRAM slot */
} RichPlan;

/* Build emit plan: greedily merge quads, then dominoes, then singles.
 * Returns entry count needed for the (aliased) pose. */
static uint16_t rich_build_plan(uint8_t pose, RichPlan *out)
{
    uint8_t eff;
    const RichPose *rp;
    const RichOam *cells;
    int i, j, n;
    int cx, cy;
    uint16_t merged = 0, singles = 0, count = 0;
    uint8_t used[RICH_MAXCELLS];

    eff = (pose == RICH_OAM_ALIAS_FROM) ? (uint8_t)RICH_OAM_ALIAS_TO : pose;
    if (eff == 0 || eff > RICH_OAM_POSE_COUNT) return 0;
    rp = &rich_poses[eff - 1];
    n = rp->oamCount;
    if (n <= 0) return 0;
    cells = &rich_oam[rp->oamFirst];

    for (i = 0; i < RICH_MAXCELLS; i++) used[i] = 0;

    /* Pass 1: full 2x2 at any 8-aligned origin -> 16x16 quad. */
    for (i = 0; i < n; i++) {
        int j1, j2, j3;
        if (used[i]) continue;
        cx = cells[i].x;
        cy = cells[i].y;
        j1 = -1; j2 = -1; j3 = -1;
        for (j = 0; j < n; j++) {
            if (cells[j].x == cx + 8 && cells[j].y == cy) j1 = j;
            if (cells[j].x == cx && cells[j].y == cy + 8) j2 = j;
            if (cells[j].x == cx + 8 && cells[j].y == cy + 8) j3 = j;
        }
        if (j1 < 0 || j2 < 0 || j3 < 0) continue;
        if (merged >= RICH_MAXMERGED) continue;
        if (used[j1] || used[j2] || used[j3]) continue;
        used[i] = used[j1] = used[j2] = used[j3] = 1;
        out[count].is16 = 1;
        out[count].x = (int16_t)cx;
        out[count].y = (int16_t)cy;
        out[count].has[0] = out[count].has[1] = out[count].has[2] = out[count].has[3] = 1;
        out[count].tile[0] = cells[i].tile;
        out[count].tile[1] = cells[j1].tile;
        out[count].tile[2] = cells[j2].tile;
        out[count].tile[3] = cells[j3].tile;
        out[count].slot = (uint16_t)(2u * merged);
        count++;
        merged++;
    }

    /* Pass 2: right domino, else down domino, else single. */
    for (i = 0; i < n; i++) {
        if (used[i]) continue;
        cx = cells[i].x;
        cy = cells[i].y;
        {
            int k;
            int jr = -1, jd = -1;
            for (k = 0; k < n; k++) {
                if (cells[k].x == cx + 8 && cells[k].y == cy && !used[k]) jr = k;
                if (cells[k].x == cx && cells[k].y == cy + 8 && !used[k]) jd = k;
            }
            if (jr >= 0 && merged < RICH_MAXMERGED) {
                used[i] = 1;
                used[jr] = 1;
                out[count].is16 = 1;
                out[count].x = (int16_t)cx;
                out[count].y = (int16_t)cy;
                out[count].has[0] = 1; out[count].has[1] = 1;
                out[count].has[2] = 0; out[count].has[3] = 0;
                out[count].tile[0] = cells[i].tile;
                out[count].tile[1] = cells[jr].tile;
                out[count].slot = (uint16_t)(2u * merged);
                count++;
                merged++;
            } else if (jd >= 0 && merged < RICH_MAXMERGED) {
                used[i] = 1;
                used[jd] = 1;
                out[count].is16 = 1;
                out[count].x = (int16_t)cx;
                out[count].y = (int16_t)cy;
                out[count].has[0] = 1; out[count].has[1] = 0;
                out[count].has[2] = 1; out[count].has[3] = 0;
                out[count].tile[0] = cells[i].tile;
                out[count].tile[2] = cells[jd].tile;
                out[count].slot = (uint16_t)(2u * merged);
                count++;
                merged++;
            }
        }
        if (!used[i]) {
            used[i] = 1;
            out[count].is16 = 0;
            out[count].x = (int16_t)cx;
            out[count].y = (int16_t)cy;
            out[count].has[0] = 1; out[count].has[1] = 0;
            out[count].has[2] = 0; out[count].has[3] = 0;
            out[count].tile[0] = cells[i].tile;
            out[count].slot = (uint16_t)(32u + singles);
            count++;
            singles++;
        }
    }
    return count;
}

uint16_t RichOam_Emit(int16_t screenX, int16_t screenY, uint8_t pose,
                      uint8_t facing, uint16_t tileBase,
                      uint16_t windowFirstEntry,
                      uint8_t *entryBase, uint8_t *sizeBase,
                      uint16_t maxEntries)
{
    RichPlan plan[64];
    uint16_t need, i;

    if (!entryBase || !sizeBase) return 0;
    if (pose == 0 || pose > RICH_OAM_POSE_COUNT) return 0;
    if (windowFirstEntry >= RICH_OAM_HARDWARE_ENTRIES) return 0;
    if (windowFirstEntry + maxEntries > RICH_OAM_HARDWARE_ENTRIES)
        maxEntries = (uint16_t)(RICH_OAM_HARDWARE_ENTRIES - windowFirstEntry);
    if (maxEntries == 0) return 0;

    need = rich_build_plan(pose, plan);
    if (need > maxEntries) need = maxEntries;

    for (i = 0; i < need; i++) {
        int32_t sx;
        int32_t sy;
        uint16_t slot;
        RichOamEnt *e;
        uint8_t fl;
        uint8_t hidden;

        if (facing) {
            sx = (int32_t)screenX + 32 - plan[i].x - (plan[i].is16 ? 16 : 8);
        } else {
            sx = (int32_t)screenX + plan[i].x - 32;
        }
        sy = (int32_t)screenY + plan[i].y - 40;
        /* OAM y is 8 bits with no ninth bit, so casting a negative y (player
         * above the viewport) or a y past 255 (falling into a pit) used to
         * wrap the cell onto the opposite edge of the screen.  Vanilla SMW
         * never writes such a cell: PlayerGFXRt_00E45D only stores when
         * (y + 0x10) < 0x100 and (x + 0x80) < 0x200, leaving the slot
         * hidden.  Do the same.  x keeps its ninth bit in the size buffer,
         * but the same range guard keeps an absurd x from wrapping too. */
        hidden = (uint8_t)((sy < 0 || sy > 0xEF ||
                            sx < -0x80 || sx > 0x17F) ? 1u : 0u);
        slot = (uint16_t)(tileBase + plan[i].slot);
        e = (RichOamEnt *)(entryBase + 4u * i);
        e->xpos = (uint8_t)sx;
        e->ypos = hidden ? 0xF0u : (uint8_t)sy;
        e->charnum = (uint8_t)(slot & 0xFFu);
        fl = 0x30u;
        if (facing) fl = (uint8_t)(fl | 0x40u);
        if (slot & 0x100u) fl = (uint8_t)(fl | 0x01u);
        e->flags = fl;
        sizeBase[i] = (uint8_t)((plan[i].is16 ? 2u : 0u)
                | (uint8_t)(hidden ? 0u : (((uint32_t)sx >> 8) & 1u)));
    }
    return need;
}

uint16_t RichOam_UploadPlan(uint8_t pose, uint16_t slotBase,
                            uint8_t *slotToAtlasTile, uint16_t slotCount)
{
    RichPlan plan[64];
    uint16_t need, i, footprint = 0;
    uint8_t eff;
    const RichPose *rp;
    const RichOam *cells;
    uint16_t ord[2048];
    int o, q, k;

    (void)slotBase;
    if (!slotToAtlasTile) return 0;
    if (pose == 0 || pose > RICH_OAM_POSE_COUNT) return 0;

    eff = (pose == RICH_OAM_ALIAS_FROM) ? (uint8_t)RICH_OAM_ALIAS_TO : pose;
    rp = &rich_poses[eff - 1];
    if (rp->oamCount <= 0) return 0;
    cells = &rich_oam[rp->oamFirst];

    /* per-pose first-appearance ordinals for the blank sentinel */
    for (o = 0; o < rp->oamCount; o++) ord[cells[o].tile] = 0xFF;
    {
        uint8_t nxt = 0, seen = 0;
        for (o = 0; o < rp->oamCount; o++) {
            if (ord[cells[o].tile] == 0xFF && seen < 0xFF) {
                ord[cells[o].tile] = nxt;
                nxt++;
                seen++;
            }
        }
    }

    need = rich_build_plan(pose, plan);
    for (i = 0; i < need; i++) {
        uint16_t s = plan[i].slot;
        uint16_t e = plan[i].is16 ? (uint16_t)(s + 17u) : s;
        if (e + 1u > footprint) footprint = (uint16_t)(e + 1u);
    }

    for (k = 0; k < slotCount && k < footprint; k++) slotToAtlasTile[k] = 0xFF;
    for (i = 0; i < need; i++) {
        uint16_t s = plan[i].slot;
        uint16_t quadSlot[4];
        quadSlot[0] = s;
        quadSlot[1] = (uint16_t)(s + 1u);
        quadSlot[2] = (uint16_t)(s + 16u);
        quadSlot[3] = (uint16_t)(s + 17u);
        for (q = 0; q < 4; q++) {
            if (plan[i].has[q] && quadSlot[q] < slotCount)
                slotToAtlasTile[quadSlot[q]] = (uint8_t)ord[plan[i].tile[q]];
        }
    }
    return footprint;
}

#endif /* RICHTER_PORT */
