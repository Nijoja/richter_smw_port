/* rich_terrain_probe.c - shared terrain classification (see .h). */
#ifdef RICHTER_PORT
#include "rich_terrain_probe.h"

int RichTerrain_TileSolid(uint8_t hi, uint8_t lo)
{
  (void)lo; /* every post-Modify non-zero hi class collides; see .h */
  return hi != 0;
}

#endif /* RICHTER_PORT */
