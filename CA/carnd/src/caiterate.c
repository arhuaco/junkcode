#include <caiterate.h>
#include <entropy_meter.h>
#include <util.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

struct CA
{
  unsigned int width;
  unsigned int rule;
  char *cell;
};

CA *
ca_create(unsigned int width, unsigned int rule)
{
  CA *new;

  MALLOC(new, sizeof(CA));

  new->rule  = rule;
  new->width = width;

  MALLOC(new->cell, width + 2);

  return new;
}

void
ca_rule_set(CA *ca, unsigned int rule)
{
  ASSERT(ca);
  ASSERT(ca->cell);
  ca->rule = rule;
}

void
ca_destroy(CA *ca)
{
  ASSERT(ca);
  ASSERT(ca->cell);

  free(ca->cell);
  free(ca);
}

void
ca_init_random(CA *ca)
{
  unsigned int i;

  for (i = 0; i < ca->width; i++)
  {
      char n = rand() % 2;
      ca->cell[i] = n;
  }
}

void
ca_init_single(CA *ca)
{
  unsigned int i;

  for (i = 0; i < ca->width; i++)
  {
      ca->cell[i] = 0;
  }

  ca->cell[ca->width/2] = 1;
}

/* This shouldn't work on a multi-threaded program */

static EntropyMeter **em = 0;
static int em_lastsize = 0;
static int em_lasth = 0;

long double
ca_entropy_measure (CA* ca, unsigned int nsteps, unsigned int H)
{
  int i;
  long double min_ent;

  if (!em || em_lastsize < ca->width || em_lasth != H)
  {
    if(em)
    {
      for (i = 0; i < em_lastsize; ++i)
        entropy_meter_destroy(em[i]);
      free(em);
    }

    MALLOC(em, sizeof(EntropyMeter *) * ca->width);

    for (i = 0; i < ca->width; ++i)
      em[i] = entropy_meter_new(H);

    em_lastsize = ca->width;
    em_lasth = H;
  }
  else
  {
    ASSERT(em_lastsize >= ca->width);

    for (i = 0; i < ca->width; ++i)
      entropy_meter_reset(em[i]);
  }

  for (i = 0; i < nsteps; ++i)
  {
    int pos;

    ca_iterate (ca, 1);

    for (pos = 0; pos < ca->width; ++pos)
      entropy_meter_count (em[pos], ca->cell[pos]);
  }

  min_ent = (long double) H;

  for (i = 0; i < ca->width; ++i)
  {
    long double ent;

    ent = entropy_meter_get_measure(em[i]);

    if (ent < min_ent)
      min_ent = ent;
  }

  return min_ent;
}

/*
 * Now we iterate the CA inplace.
 * I sould've done this a long time ago.
 *
 * The ca array _must_ have two extra locations.
 */

void ca_iterate (CA *ca, unsigned int steps)
{
  unsigned int i, col, lookup;

  ASSERT(ca);
  ASSERT(steps);
  ASSERT(ca->cell);
  ASSERT(ca->width > 10);

  for (i = 0; i < steps; i++)
  {
     ca->cell[ca->width]     = ca->cell[0];
     ca->cell[ca->width + 1] = ca->cell[1];

     lookup = ca->cell[ca->width - 2] << 3 |
              ca->cell[ca->width - 1] << 2 |
              ca->cell[0] << 1 |
              ca->cell[1];

     for (col = 0; col < ca->width; col++)
     {
        lookup = (lookup << 1 | ca->cell[col + 2]) & 0x001F;

        ASSERT(lookup >=0 && lookup <= 31);

        ca->cell[col] = (ca->rule >> lookup) & 1u;
     }
  }
}

/*  returns (nbytes - bytes_written) */

/* TODO: Using static variables to keep the state */

int
ca_to_file (CA *ca, int nbytes, FILE *p)
{
  static uint32_t cache = 0;
  static unsigned int bits = 0;

  unsigned int i;

  ASSERT(ca);
  ASSERT(p);
  ASSERT(nbytes >= 0 && nbytes % (int)sizeof(cache) == 0);

  for (i = 0; i < ca->width && nbytes > 0; ++i)
  {
    cache |= (uint32_t)ca->cell[i] << bits;

    if (++bits == 32)
    {
      if (fwrite(&cache, sizeof(cache), 1, p) != 1)
      {
        perror("fwrite");
        exit(EXIT_FAILURE);
      }
      bits = 0;
      cache = 0;
      nbytes -= sizeof(cache);
    }
  }

  return nbytes;
}
