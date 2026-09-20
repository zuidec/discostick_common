/*
 * fault_log.h
 *
 *  Created on: Sep 18, 2026
 *      Author: zuidec
 */

#ifndef INC_FAULT_LOG_H_
#define INC_FAULT_LOG_H_

#ifdef __cplusplus
extern "C" {
#endif

void fault_log_init(void);
void fault_log_stage(const char* level, const char* message);
void fault_log_update(void);
void fault_log_flush(void);

#ifdef __cplusplus
}
#endif

#endif /* INC_FAULT_LOG_H_ */
