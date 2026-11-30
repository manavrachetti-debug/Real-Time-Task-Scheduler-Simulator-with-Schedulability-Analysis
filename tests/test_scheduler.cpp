#include <gtest/gtest.h>
#include <cstdio>
#include "validation.h"
#include "file_handler.h"
#include "priority_queue.h"
#include "analysis.h"
#include "scheduler.h"

namespace {

int deadline_cmp(const Job *a, const Job *b) {
    if (a->absolute_deadline != b->absolute_deadline) {
        return (a->absolute_deadline < b->absolute_deadline) ? -1 : 1;
    }
    return 0;
}

}  // namespace

/* --- 1. Validation Module Tests (Positive, Negative, Boundary) --- */

TEST(ValidationTest, TaskNamePositiveAndNegative) {
    EXPECT_EQ(validate_task_name("Sensor_1"), STATUS_OK);
    EXPECT_EQ(validate_task_name("a"), STATUS_OK);
    EXPECT_EQ(validate_task_name(""), ERR_INVALID_NAME);
    EXPECT_EQ(validate_task_name("Bad-Name"), ERR_INVALID_NAME);
    EXPECT_EQ(validate_task_name(nullptr), ERR_NULL_POINTER);
}

TEST(ValidationTest, IntegerParsingAndBoundaries) {
    int parsed_val = 0;

    EXPECT_EQ(parse_int_strict("42", &parsed_val), STATUS_OK);
    EXPECT_EQ(parsed_val, 42);
    EXPECT_EQ(parse_int_strict("0", &parsed_val), STATUS_OK);
    EXPECT_EQ(parsed_val, 0);

    EXPECT_EQ(parse_int_strict("42a", &parsed_val), ERR_INVALID_NUMBER);
    EXPECT_EQ(parse_int_strict("", &parsed_val), ERR_INVALID_NUMBER);
    EXPECT_EQ(parse_int_strict("99999999999999999999", &parsed_val), ERR_INVALID_NUMBER);
}

TEST(ValidationTest, TaskStructBoundsAndEqualityBoundary) {
    Task valid_task = {1, "Sensor_A", 20, 5};
    Task full_util_boundary = {2, "Exact_Fit", 10, 10};
    Task zero_id_task = {0, "Sensor_A", 20, 5};
    Task zero_period_task = {1, "Sensor_A", 0, 5};
    Task wcet_exceeds_period = {1, "Sensor_A", 20, 25};

    EXPECT_EQ(validate_task(&valid_task), STATUS_OK);
    EXPECT_EQ(validate_task(&full_util_boundary), STATUS_OK);
    EXPECT_EQ(validate_task(&zero_id_task), ERR_INVALID_ID);
    EXPECT_EQ(validate_task(&zero_period_task), ERR_INVALID_PERIOD);
    EXPECT_EQ(validate_task(&wcet_exceeds_period), ERR_INVALID_EXEC_TIME);
}

/* --- 2. File Handler Module Tests --- */

TEST(FileHandlerTest, ParseCsvLineValidAndMalformed) {
    Task parsed{};

    EXPECT_EQ(parse_task_line("1, Motor_Ctrl , 50 , 10", &parsed), STATUS_OK);
    EXPECT_EQ(parsed.id, 1);
    EXPECT_STREQ(parsed.name, "Motor_Ctrl");
    EXPECT_EQ(parsed.period_ms, 50);
    EXPECT_EQ(parsed.exec_time_ms, 10);

    EXPECT_EQ(parse_task_line("1,Motor_Ctrl,50", &parsed), ERR_FILE_FORMAT);
    EXPECT_EQ(parse_task_line("1,Motor_Ctrl,50,10,99", &parsed), ERR_FILE_FORMAT);
}

TEST(FileHandlerTest, TaskSetDynamicGrowthAndDuplicateRejection) {
    TaskSet set{};
    Task t1 = {1, "T1", 10, 1};
    Task t2 = {2, "T2", 20, 1};
    Task t3 = {3, "T3", 30, 1};
    Task t4 = {4, "T4", 40, 1};
    Task t5 = {5, "T5", 50, 1};
    Task duplicate_id = {1, "Dup", 60, 1};

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    EXPECT_EQ(task_set_add(&set, &t1), STATUS_OK);
    EXPECT_EQ(task_set_add(&set, &t2), STATUS_OK);
    EXPECT_EQ(task_set_add(&set, &t3), STATUS_OK);
    EXPECT_EQ(task_set_add(&set, &t4), STATUS_OK);
    EXPECT_EQ(task_set_add(&set, &t5), STATUS_OK);  // Triggers realloc past initial capacity
    EXPECT_EQ(set.count, 5);

    EXPECT_EQ(task_set_add(&set, &duplicate_id), ERR_DUPLICATE_ID);
    task_set_free(&set);
}

TEST(FileHandlerTest, MissingFileReturnsOpenError) {
    TaskSet set{};
    int bad_line = 0;

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    EXPECT_EQ(load_tasks_from_csv("nonexistent_tasks_file.csv", &set, &bad_line), ERR_FILE_OPEN);
    task_set_free(&set);
}

/* --- 3. Priority Queue Module Tests --- */

TEST(PriorityQueueTest, OrdersByDeadlineAndHandlesEmptyPop) {
    PriorityQueue pq{};
    Job j1 = {0, 1, 0, 30, 2, 30};
    Job j2 = {1, 1, 0, 10, 1, 10};
    Job j3 = {2, 1, 0, 20, 3, 20};
    Job popped{};

    ASSERT_EQ(pq_init(&pq, 2, deadline_cmp), STATUS_OK);
    EXPECT_EQ(pq_pop(&pq, &popped), ERR_HEAP_EMPTY);

    EXPECT_EQ(pq_push(&pq, &j1), STATUS_OK);
    EXPECT_EQ(pq_push(&pq, &j2), STATUS_OK);
    EXPECT_EQ(pq_push(&pq, &j3), STATUS_OK);  // Triggers dynamic resize from capacity 2 -> 4
    EXPECT_EQ(pq_size(&pq), 3);

    EXPECT_EQ(pq_pop(&pq, &popped), STATUS_OK);
    EXPECT_EQ(popped.task_index, 1);
    EXPECT_EQ(popped.absolute_deadline, 10);

    EXPECT_EQ(pq_pop(&pq, &popped), STATUS_OK);
    EXPECT_EQ(popped.task_index, 2);
    EXPECT_EQ(popped.absolute_deadline, 20);

    pq_free(&pq);
}

TEST(PriorityQueueTest, PeekDoesNotRemoveTopElement) {
    PriorityQueue pq{};
    Job j1 = {0, 1, 0, 25, 4, 25};
    Job j2 = {1, 1, 0, 15, 2, 15};
    Job peeked{};

    ASSERT_EQ(pq_init(&pq, 2, deadline_cmp), STATUS_OK);
    EXPECT_EQ(pq_peek(&pq, &peeked), ERR_HEAP_EMPTY);

    EXPECT_EQ(pq_push(&pq, &j1), STATUS_OK);
    EXPECT_EQ(pq_push(&pq, &j2), STATUS_OK);

    EXPECT_EQ(pq_peek(&pq, &peeked), STATUS_OK);
    EXPECT_EQ(peeked.absolute_deadline, 15);
    EXPECT_EQ(pq_size(&pq), 2);

    pq_free(&pq);
}

/* --- 4. Schedulability Analysis Module Tests --- */

TEST(AnalysisTest, HarmonicSetGuaranteedUnderRMS) {
    TaskSet set{};
    Task t1 = {1, "A", 10, 2};
    Task t2 = {2, "B", 20, 4};
    Task t3 = {3, "C", 40, 8};
    SchedAnalysis analysis{};

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t1), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t2), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t3), STATUS_OK);

    EXPECT_NEAR(calculate_utilization(&set), 0.60, 1e-6);
    ASSERT_EQ(analyze_schedulability(&set, POLICY_RMS, &analysis), STATUS_OK);
    EXPECT_EQ(analysis.hyperperiod_ms, 40);
    EXPECT_EQ(analysis.verdict, VERDICT_GUARANTEED);

    task_set_free(&set);
}

TEST(AnalysisTest, OverloadSetMarkedNotSchedulable) {
    TaskSet set{};
    Task t1 = {1, "A", 10, 6};
    Task t2 = {2, "B", 10, 5};
    SchedAnalysis analysis{};

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t1), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t2), STATUS_OK);

    EXPECT_NEAR(calculate_utilization(&set), 1.10, 1e-6);
    ASSERT_EQ(analyze_schedulability(&set, POLICY_EDF, &analysis), STATUS_OK);
    EXPECT_EQ(analysis.verdict, VERDICT_NOT_SCHEDULABLE);

    task_set_free(&set);
}

/* --- 5. Scheduler Simulation Module Tests --- */

TEST(SchedulerTest, RmsMissesDeadlineWhereEdfSucceeds) {
    TaskSet set{};
    Task t1 = {1, "Fast", 5, 2};
    Task t2 = {2, "Slow", 7, 4};
    SimulationResult rms_sim{};
    SimulationResult edf_sim{};

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t1), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t2), STATUS_OK);

    ASSERT_EQ(simulate_schedule(&set, POLICY_RMS, &rms_sim), STATUS_OK);
    EXPECT_GT(rms_sim.total_deadline_misses, 0);

    ASSERT_EQ(simulate_schedule(&set, POLICY_EDF, &edf_sim), STATUS_OK);
    EXPECT_EQ(edf_sim.total_deadline_misses, 0);
    EXPECT_EQ(edf_sim.busy_ms, 34);
    EXPECT_EQ(edf_sim.idle_ms, 1);

    free_simulation_result(&rms_sim);
    free_simulation_result(&edf_sim);
    task_set_free(&set);
}

TEST(SchedulerTest, HyperperiodLimitBoundaryRejected) {
    TaskSet set{};
    Task t1 = {1, "P1", 101, 1};
    Task t2 = {2, "P2", 103, 1};  // LCM = 10403 > MAX_HYPERPERIOD_MS (10000)
    SimulationResult sim{};

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t1), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t2), STATUS_OK);

    EXPECT_EQ(simulate_schedule(&set, POLICY_RMS, &sim), ERR_HYPERPERIOD_LIMIT);

    task_set_free(&set);
}