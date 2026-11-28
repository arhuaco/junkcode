#include <util.h>

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define PROGRAM_NAME "n-best"
#define DEBUG 1
#define MINIMUM_ENTROPY 3.8

typedef struct 
{
  uint32_t rule;      /* rule */
  float ent;          /* entropy */
} NODE;

static int
node_comparator (const void *left, const void *right)
{
  const NODE *a = left;
  const NODE *b = right;

  if(a->ent > b->ent) /* the comparison is inverted */
    return -1;

  if(a->ent < b->ent)
    return 1;

  return (a->rule > b->rule) - (a->rule < b->rule);
}

static size_t
score_count(FILE *file)
{
  long bytes;

  if (fseek(file, 0, SEEK_END) != 0 || (bytes = ftell(file)) < 0 ||
      fseek(file, 0, SEEK_SET) != 0)
  {
    perror("seeking score file");
    exit(EXIT_FAILURE);
  }
  if ((uintmax_t)bytes % sizeof(float) != 0 ||
      (uintmax_t)bytes / sizeof(float) > SIZE_MAX / sizeof(NODE))
  {
    fprintf(stderr, "Invalid score file size: %ld bytes\n", bytes);
    exit(EXIT_FAILURE);
  }
  return (size_t)((uintmax_t)bytes / sizeof(float));
}

static void
get_n_best(size_t lambda_bits, size_t n_best, FILE **p)
{
  size_t total_count = 0, n_considered = 0;
  size_t n_floats = score_count(p[0]);
  NODE *all = NULL;

  for (size_t file = 1; p[file]; ++file)
    if (score_count(p[file]) != n_floats)
    {
      fprintf(stderr, "Score files contain different numbers of records\n");
      exit(EXIT_FAILURE);
    }

  if (n_floats != 0)
  {
    MALLOC(all, n_floats * sizeof(NODE));
  }

  fprintf(stderr, "Floats in file: %zu\n", n_floats);

  /* Match checkmany's order: even rules with the requested number of bits. */
  for (uint64_t rule = 0; rule <= UINT32_MAX && total_count < n_floats; rule += 2)
  {
    size_t match_count = 0;
    for (uint32_t bits = (uint32_t)rule; bits != 0; bits &= bits - 1)
      if (++match_count > lambda_bits)
        break;

    if (match_count == lambda_bits) /* this rule is OK */
    {
      float min_ent = INFINITY;

      for (size_t file = 0; p[file]; ++file)
      {
        float ent;
        if (1 != fread(&ent, sizeof(ent), 1, p[file]) || !isfinite(ent))
        {
          fprintf(stderr, "Could not read a finite score at record %zu\n", total_count);
          exit(EXIT_FAILURE);
        }

        if (ent < min_ent)
          min_ent = ent;
      }

      if (min_ent > MINIMUM_ENTROPY)
      {
        all[n_considered].rule = (uint32_t)rule;
        all[n_considered].ent = min_ent;
        ++n_considered;
      }

      total_count++;
    }
  }

  if (total_count != n_floats)
  {
    fprintf(stderr, "More score records than rules with %zu set bits\n", lambda_bits);
    exit(EXIT_FAILURE);
  }

  fprintf(stderr, "Considered %zu\n", n_considered);
  
  if (n_considered < n_best)
  {
    n_best = n_considered;
    fprintf(stderr, "Warning: returning only %zu rules\n", n_considered);
  }

  if (n_considered > 1)
    qsort(all, n_considered, sizeof(NODE), node_comparator);

  for (size_t i = 0; i < n_best; ++i)
    printf("%zu %" PRIu32 " %g\n", i, all[i].rule, all[i].ent);
  free(all);
}

static size_t
parse_count(const char *text)
{
  char *end;
  errno = 0;
  uintmax_t value = strtoumax(text, &end, 10);
  if (*text < '0' || *text > '9' || *end || errno == ERANGE || value > SIZE_MAX)
  {
    fprintf(stderr, "Invalid count: %s\n", text);
    exit(EXIT_FAILURE);
  }
  return (size_t)value;
}

int main(int argc, char *argv[])
{
  FILE **f;
  int i;
  int n_files = argc - 3;

  if (argc < 4)
  {
    fprintf(stderr, "usage: %s lambda_bits N-best file0 file1 ...\n", PROGRAM_NAME);
    exit(EXIT_FAILURE);
  }

  size_t lambda_bits = parse_count(argv[1]);
  size_t n_best = parse_count(argv[2]);
  if (lambda_bits > 31)
  {
    fprintf(stderr, "An even rule has at most 31 set bits\n");
    return EXIT_FAILURE;
  }

  MALLOC(f, sizeof(FILE*) * (n_files + 1));
  f[n_files] = NULL;

  fprintf(stderr, "%d files\n%zu bits\n", n_files, lambda_bits);


  for (i = 0; i < n_files; ++i)
  {
    char* name = argv[argc - 1 - i];

    if (!(f[i] = fopen(name, "rb")))
    {
      fprintf(stderr, "Couldn't open %s for reading\n", name);
      exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Opened %s\n", name);
  }

  get_n_best(lambda_bits, n_best, f);

  for (i = 0; i < n_files; ++i)
    fclose(f[i]);
  free(f);

  return EXIT_SUCCESS;
}
