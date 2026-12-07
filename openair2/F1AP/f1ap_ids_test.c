/*
 * SPDX-License-Identifier: LicenseRef-CSSL-1.0
 */

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <pthread.h>
#include "common/utils/assertions.h"
#include "f1ap_ids.h"

void du_data_test()
{
  du_init_f1_ue_data();
  int rnti = 13;
  f1_ue_data_t data = {.secondary_ue = 1};
  bool ret = du_add_f1_ue_data(rnti, &data);
  DevAssert(ret);
  ret = du_add_f1_ue_data(rnti, &data);
  DevAssert(!ret);
  bool exists = du_exists_f1_ue_data(rnti);
  DevAssert(exists);
  f1_ue_data_t rdata = du_get_f1_ue_data(rnti);
  DevAssert(rdata.secondary_ue == data.secondary_ue);
  rdata.secondary_ue = 0;
  ret = du_try_get_f1_ue_data(rnti, &rdata);
  DevAssert(ret && rdata.secondary_ue == data.secondary_ue);
  ret = du_remove_f1_ue_data(rnti);
  DevAssert(ret);
  rdata.secondary_ue = 123;
  ret = du_try_get_f1_ue_data(rnti, &rdata);
  DevAssert(!ret && rdata.secondary_ue == 123);
}

typedef struct {
  pthread_barrier_t start;
} du_lookup_race_t;

static const f1_ue_data_t lookup_values[2] = {
    {.secondary_ue = 101, .e1_assoc_id = 201, .du_assoc_id = 301},
    {.secondary_ue = 102, .e1_assoc_id = 202, .du_assoc_id = 302},
};

static void *du_lookup_writer(void *arg)
{
  du_lookup_race_t *race = arg;
  pthread_barrier_wait(&race->start);
  for (int i = 0; i < 50000; ++i) {
    bool added = du_add_f1_ue_data(14, &lookup_values[i & 1]);
    DevAssert(added);
    bool removed = du_remove_f1_ue_data(14);
    DevAssert(removed);
  }
  return NULL;
}

static void *du_lookup_reader(void *arg)
{
  du_lookup_race_t *race = arg;
  pthread_barrier_wait(&race->start);
  for (int i = 0; i < 50000; ++i) {
    f1_ue_data_t value;
    if (!du_try_get_f1_ue_data(14, &value))
      continue;
    bool first = value.secondary_ue == lookup_values[0].secondary_ue
                 && value.e1_assoc_id == lookup_values[0].e1_assoc_id
                 && value.du_assoc_id == lookup_values[0].du_assoc_id;
    bool second = value.secondary_ue == lookup_values[1].secondary_ue
                  && value.e1_assoc_id == lookup_values[1].e1_assoc_id
                  && value.du_assoc_id == lookup_values[1].du_assoc_id;
    DevAssert(first || second);
  }
  return NULL;
}

void du_lookup_race_test()
{
  du_lookup_race_t race;
  int result = pthread_barrier_init(&race.start, NULL, 3);
  DevAssert(result == 0);
  pthread_t writer, reader1, reader2;
  result = pthread_create(&writer, NULL, du_lookup_writer, &race);
  DevAssert(result == 0);
  result = pthread_create(&reader1, NULL, du_lookup_reader, &race);
  DevAssert(result == 0);
  result = pthread_create(&reader2, NULL, du_lookup_reader, &race);
  DevAssert(result == 0);
  result = pthread_join(writer, NULL);
  DevAssert(result == 0);
  result = pthread_join(reader1, NULL);
  DevAssert(result == 0);
  result = pthread_join(reader2, NULL);
  DevAssert(result == 0);
  result = pthread_barrier_destroy(&race.start);
  DevAssert(result == 0);
  f1_ue_data_t value;
  bool found = du_try_get_f1_ue_data(14, &value);
  DevAssert(!found);
}

void cu_data_test()
{
  cu_init_f1_ue_data();
  int ue_id = 13;
  f1_ue_data_t data = {.secondary_ue = 1};
  bool ret = cu_add_f1_ue_data(ue_id, &data);
  DevAssert(ret);
  ret = cu_add_f1_ue_data(ue_id, &data);
  DevAssert(!ret);
  data.secondary_ue = 2;
  ret = cu_update_f1_ue_data(ue_id, &data);
  bool exists = cu_exists_f1_ue_data(ue_id);
  DevAssert(exists);
  f1_ue_data_t rdata = cu_get_f1_ue_data(ue_id);
  DevAssert(rdata.secondary_ue == data.secondary_ue);

  rdata.secondary_ue = 3;
  // overwrite once more
  ret = cu_update_f1_ue_data(ue_id, &rdata);
  DevAssert(ret);
  exists = cu_exists_f1_ue_data(ue_id);
  DevAssert(exists);
  f1_ue_data_t r2data = cu_get_f1_ue_data(ue_id);
  DevAssert(r2data.secondary_ue == rdata.secondary_ue);
}

int main()
{
  du_data_test();
  du_lookup_race_test();
  cu_data_test();
  return 0;
}
