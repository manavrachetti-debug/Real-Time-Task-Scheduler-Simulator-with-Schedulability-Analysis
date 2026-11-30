#include <gtest/gtest.h>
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

TEST(ValidationTest, TaskNameAndIntegerParsing) {
    int parsed_val = 0;

    EXPECT_EQ(validate_task_name("Sensor_1"), STATUS_OK);
    EXPECT_EQ(validate_task_name("a"), STATUS_OK);
    EXPECT_EQ(validate_task_name(""), ERR_INVALID_NAME);
    EXPECT_EQ(validate_task_name("Bad-Name"), ERR_INVALID_NAME);

    EXPECT_EQ(parse_int_strict("42", &parsed_val), STATUS_OK);
    EXPECT_EQ(parsed_val, 42);
    EXPECT_EQ(parse_int_strict("42a", &parsed_val), ERR_INVALID_NUMBER);
    EXPECT_EQ(parse_int_strict("", &parsed_val), ERR_INVALID_NUMBER);
}

TEST(ValidationTest, TaskStructBounds) {
    Task valid_task = {1, "Sensor_A", 20, 5};
    Task zero_id_task = {0, "Sensor_A", 20, 5};
    Task zero_period_task = {1, "Sensor_A", 0, 5};
    Task wcet_exceeds_period = {1, "Sensor_A", 20, 25};

    EXPECT_EQ(validate_task(&valid_task), STATUS_OK);
    EXPECT_EQ(validate_task(&zero_id_task), ERR_INVALID_ID);
    EXPECT_EQ(validate_task(&zero_period_task), ERR_INVALID_PERIOD);
    EXPECT_EQ(validate_task(&wcet_exceeds_period), ERR_INVALID_EXEC_TIME);
}

TEST(FileHandlerTest, ParseCsvAndManageTaskSet) {
    Task parsed{};
    TaskSet set{};
    Task t1 = {1, "T1", 10, 2};
    Task duplicate_id = {1, "T2", 20, 4};

    EXPECT_EQ(parse_task_line("1, Motor_Ctrl , 50 , 10", &parsed), STATUS_OK);
    EXPECT_EQ(parsed.id, 1);
    EXPECT_STREQ(parsed.name, "Motor_Ctrl");
    EXPECT_EQ(parsed.period_ms, 50);
    EXPECT_EQ(parsed.exec_time_ms, 10);

    EXPECT_EQ(parse_task_line("1,Motor_Ctrl,50", &parsed), ERR_FILE_FORMAT);

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    EXPECT_EQ(task_set_add(&set, &t1), STATUS_OK);
    EXPECT_EQ(task_set_add(&set, &duplicate_id), ERR_DUPLICATE_ID);
    task_set_free(&set);
}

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
    EXPECT_EQ(pq_push(&pq, &j3), STATUS_OK);
    EXPECT_EQ(pq_size(&pq), 3);

    EXPECT_EQ(pq_pop(&pq, &popped), STATUS_OK);
    EXPECT_EQ(popped.task_index, 1);
    EXPECT_EQ(popped.absolute_deadline, 10);

    EXPECT_EQ(pq_pop(&pq, &popped), STATUS_OK);
    EXPECT_EQ(popped.task_index, 2);
    EXPECT_EQ(popped.absolute_deadline, 20);

    pq_free(&pq);
}

TEST(SchedulerAnalysisTest, HarmonicSetSchedulesWithoutMisses) {
    TaskSet set{};
    Task t1 = {1, "A", 10, 2};
    Task t2 = {2, "B", 20, 4};
    Task t3 = {3, "C", 40, 8};
    SchedAnalysis analysis{};
    SimulationResult sim{};

    ASSERT_EQ(task_set_init(&set), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t1), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t2), STATUS_OK);
    ASSERT_EQ(task_set_add(&set, &t3), STATUS_OK);

    EXPECT_NEAR(calculate_utilization(&set), 0.60, 1e-6);
    ASSERT_EQ(analyze_schedulability(&set, POLICY_RMS, &analysis), STATUS_OK);
    EXPECT_EQ(analysis.hyperperiod_ms, 40);
    EXPECT_EQ(analysis.verdict, VERDICT_GUARANTEED);

    ASSERT_EQ(simulate_schedule(&set, POLICY_EDF, &sim), STATUS_OK);
    EXPECT_EQ(sim.total_deadline_misses, 0);
    EXPECT_EQ(sim.busy_ms, 24);
    EXPECT_EQ(sim.idle_ms, 16);

    free_simulation_result(&sim);
    task_set_free(&set);
}