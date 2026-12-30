#include "control/remote_control.h"

#include <stdbool.h>
#include <stddef.h>

#include "esp_log.h"

#include "board.h"
#include "hardware/buzzer.h"
#include "hardware/ir_remote.h"
#include "hardware/motors.h"
#include "hardware/servos.h"
#include "system/firmware_update.h"

/*
 * Everything here runs in the IR receiver's task, one key event at a time. The actions take a few
 * ms at most, much less than the time between two signals, so they need no task of their own.
 */

static const char *TAG = "remote";

/* How long one signal lasts: two repeats (~108 ms each) and some slack, so losing one is no problem. */
#define SIGNAL_MS           250
#define DRIVE_SPEED         40      /* percent, like the web page's initial speed limit */
#define HEAD_STEP_DEG       3       /* per signal: ~28 deg/s while held */
#define HORN_HZ             1000

typedef enum {
    ACTION_DRIVE,
    ACTION_TURN_HEAD,
    ACTION_CENTRE_HEAD,
    ACTION_HORN,
} action_type_t;

typedef struct {
    ir_key_t key;
    action_type_t type;
    union {
        struct {
            int left, right;        /* percent */
        } drive;
        struct {
            servo_id_t servo;
            int step_deg;
        } head;
    };
} action_t;

static const action_t ACTIONS[] = {
    { IR_KEY_PLUS,  ACTION_DRIVE, .drive = { DRIVE_SPEED, DRIVE_SPEED } },
    { IR_KEY_MINUS, ACTION_DRIVE, .drive = { -DRIVE_SPEED, -DRIVE_SPEED } },
    { IR_KEY_PREV,  ACTION_DRIVE, .drive = { -DRIVE_SPEED, DRIVE_SPEED } },
    { IR_KEY_NEXT,  ACTION_DRIVE, .drive = { DRIVE_SPEED, -DRIVE_SPEED } },
    { IR_KEY_2,     ACTION_TURN_HEAD, .head = { SERVO_TILT, HEAD_STEP_DEG } },
    { IR_KEY_8,     ACTION_TURN_HEAD, .head = { SERVO_TILT, -HEAD_STEP_DEG } },
    { IR_KEY_4,     ACTION_TURN_HEAD, .head = { SERVO_PAN, -HEAD_STEP_DEG } },
    { IR_KEY_6,     ACTION_TURN_HEAD, .head = { SERVO_PAN, HEAD_STEP_DEG } },
    { .key = IR_KEY_5, .type = ACTION_CENTRE_HEAD },
    { .key = IR_KEY_C, .type = ACTION_HORN },
};

/*
 * A repeat only continues a movement that is still running. If someone stopped the car or drives it
 * from the web page meanwhile, a key that is still held must not start it again.
 */
static void drive(int left, int right, bool repeat)
{
    if (!motors_ready()) {
        return;
    }
    if (repeat) {
        motors_extend_sides(left, right, SIGNAL_MS);
    } else if (motors_set_sides(left, right, SIGNAL_MS) == ESP_ERR_NOT_ALLOWED) {
        ESP_LOGW(TAG, "Battery empty, motors blocked");
    }
}

static void turn_head(servo_id_t servo, int step_deg)
{
    if (!servos_ready()) {
        return;
    }
    servo_info_t info;
    servos_get_info(servo, &info);
    int angle = info.angle_deg + step_deg;
    if (angle < info.min_deg) {
        angle = info.min_deg;
    } else if (angle > info.max_deg) {
        angle = info.max_deg;
    }
    if (angle != info.angle_deg) {
        servos_set(servo, angle);
    }
}

static void centre_head(void)
{
    if (servos_ready()) {
        servos_set(SERVO_PAN, BOARD_SERVO_HOME_DEG);
        servos_set(SERVO_TILT, BOARD_SERVO_HOME_DEG);
    }
}

static void sound_horn(bool repeat)
{
    /* Like driving: a repeat doesn't start a horn that was stopped from elsewhere. */
    if (buzzer_ready() && (!repeat || buzzer_playing())) {
        buzzer_hold(HORN_HZ, SIGNAL_MS);
    }
}

static void run(const action_t *action, bool repeat)
{
    switch (action->type) {
    case ACTION_DRIVE:
        drive(action->drive.left, action->drive.right, repeat);
        break;
    case ACTION_TURN_HEAD:
        turn_head(action->head.servo, action->head.step_deg);
        break;
    case ACTION_CENTRE_HEAD:
        if (!repeat) {
            centre_head();
        }
        break;
    case ACTION_HORN:
        sound_horn(repeat);
        break;
    }
}

static void on_key(ir_key_t key, bool repeat)
{
    if (firmware_updating()) {
        return; /* writing flash holds everything up, also what stops the wheels */
    }
    for (size_t i = 0; i < sizeof(ACTIONS) / sizeof(ACTIONS[0]); i++) {
        if (ACTIONS[i].key == key) {
            run(&ACTIONS[i], repeat);
            return;
        }
    }
}

void remote_control_start(void)
{
    ir_remote_on_key(on_key);
}
