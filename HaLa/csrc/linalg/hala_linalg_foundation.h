#pragma once

#include "../include/hala_linalg_foundation.h"

#ifdef __cplusplus
extern "C" {
#endif

HALA_EXPORT const char* hala_linalg_dense_foundation_packet_json(void);
HALA_EXPORT const char* hala_linalg_dense_task_sheet_jsonl(void);
HALA_EXPORT const char* hala_linalg_dense_acceptance_report_json(void);
HALA_EXPORT const char* hala_linalg_dense_foundation_readiness_json(void);
HALA_EXPORT const char* hala_linalg_dense_workspace_entry_json(void);
HALA_EXPORT int32_t hala_linalg_dense_asset_count(void);
HALA_EXPORT const char* hala_linalg_dense_asset_name_at(int32_t index);
HALA_EXPORT const char* hala_linalg_dense_asset_path(const char* asset_name);
HALA_EXPORT const char* hala_linalg_dense_asset_text(const char* asset_name);

#ifdef __cplusplus
}
#endif
