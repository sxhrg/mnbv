# Hola Tests

if(HOLA_BUILD_TESTS)
    add_executable(hola_tests
        test_main.cpp
        test_core_foundation.cpp
        test_algo_descriptors.cpp
        test_algo_sparse_matrix.cpp
        test_algo_special_functions.cpp
        test_algo_integration.cpp
        test_algo_timing.cpp
        test_algo_vector_ops.cpp
        test_rational.cpp
        test_timecode.cpp
        test_buffer.cpp
        test_node.cpp
        test_timeline.cpp
        test_editing.cpp
        test_editing_deep.cpp
        test_performance_monitor.cpp
        test_effects.cpp
        test_animation.cpp
        test_audio.cpp
        test_audio_loudness.cpp
        test_stabilizer.cpp
        test_color.cpp
        test_color_grading.cpp
        test_scopes.cpp
        test_compositing.cpp
        test_algo_foundation.cpp
        test_denoise.cpp
        test_workflow.cpp
        test_json.cpp
        test_math.cpp
        test_typed_id.cpp
        test_containers.cpp
        test_queues.cpp
        test_string_path.cpp
        test_task_graph.cpp
        test_config.cpp
        test_service_registry.cpp
        test_storage.cpp
        test_media_fmt.cpp
        test_media_fmt_deep.cpp
        test_image.cpp
        test_colorscience.cpp
        test_color_deep.cpp
        test_dsp.cpp
        test_dsp_deep.cpp
        test_dsp_deep2.cpp
        test_video.cpp
        test_geo.cpp
        test_geo_deep.cpp
        test_automation.cpp
        test_automation_deep.cpp
        test_rhi.cpp
        test_expr.cpp
        test_expr_deep.cpp
        test_expr_deep2.cpp
        test_text.cpp
        test_text_deep.cpp
        test_cv.cpp
        test_cv_deep.cpp
        test_diag.cpp
        test_health_session_reporter.cpp
        test_diag_deep.cpp
        test_security.cpp
        test_security_deep.cpp
        test_security_deep2.cpp
        test_ml.cpp
        test_ml_deep.cpp
        test_ml_deep2.cpp
        test_runtime_workspace.cpp
        test_simd.cpp
        test_simd_deep.cpp
        test_simd_deep2.cpp
        test_img_deep.cpp
        test_video_deep.cpp
        test_video_deep2.cpp
        test_deep_infra.cpp
        test_lifecycle_kernel.cpp
        test_launch_pipeline.cpp
        test_session_runtime.cpp
        test_node_deep.cpp
        test_rhi_deep.cpp
        test_rhi_deep2.cpp
        test_rhi_deep3.cpp
        test_ai.cpp
        test_scene3d.cpp
        test_scene3d_deep.cpp
        test_scene3d_device_backend_production.cpp
        test_workflow_deep.cpp
        test_timeline_deep.cpp
        test_audio_deep.cpp
        test_app_deep.cpp
        test_plugin_catalog.cpp
        test_launch_options.cpp
        test_animation_deep.cpp
        test_ofx_deep.cpp
        test_render_deep.cpp
        test_render_device_backend.cpp
        test_gpu_deep.cpp
        test_compositing_deep.cpp
        test_effects_deep.cpp
        test_ui_deep.cpp
        test_workbench_session.cpp
        test_colorscience_deep.cpp
        test_ofx_deep2.cpp
        test_media_fmt_deep2.cpp
        test_node_deep2.cpp
        test_type_meta.cpp
        test_sparse_set.cpp
        test_feature_flags.cpp
        test_async_task.cpp
        test_metadata_db.cpp
        test_vfs.cpp
        test_tiered_storage.cpp
        test_tiered_storage_snapshot.cpp
        test_scalar_math.cpp
        test_numeric_diff.cpp
        test_sparse_matrix.cpp
        test_mesh_topology.cpp
        test_units.cpp
        test_geometry2d.cpp
        test_pixel_format.cpp
        test_img_document.cpp
        test_blend_mode.cpp
        test_inpaint.cpp
        test_byte_stream.cpp
        test_media_metadata.cpp
        test_exchange_package.cpp
        test_audio_buffer2.cpp
        test_spectrum.cpp
        test_source_separation.cpp
        test_video_frame2.cpp
        test_frame_interp.cpp
        test_subtitle_burn.cpp
        test_color_space_registry.cpp
        test_aces_transform.cpp
        test_color_match.cpp
        test_working_color_production.cpp
        test_font_parser2.cpp
        test_text_style.cpp
        test_table_layout.cpp
        test_node_schema.cpp
        test_eval_scheduler.cpp
        test_asset_binding.cpp
        test_gpu_device2.cpp
        test_shader_ir.cpp
        test_gpu_transfer.cpp
        test_script_bridge.cpp
        test_audit_trail.cpp
        test_event_bus.cpp
        test_notebook_session_bridge.cpp
        test_tensor2.cpp
        test_memory_planner.cpp
        test_dataset_manifest.cpp
        test_feature_detect.cpp
        test_pose_keypoints.cpp
        test_ocr_region.cpp
        test_permission_model.cpp
        test_log_sanitizer.cpp
        test_offline_policy.cpp
        test_log_sink.cpp
        test_test_host.cpp
        test_gpu_regression.cpp
        test_cpu_detect.cpp
        test_simd_vec.cpp
        test_kernel_tuner.cpp
        test_forwarded_launch_contract.cpp
    )

    add_executable(hola_runtime_workspace_tests
        test_main.cpp
        test_runtime_workspace.cpp
    )

    add_executable(test_img_document
        test_main.cpp
        test_img_document.cpp
    )

    add_executable(hola_forwarded_launch_contract_tests
        test_main.cpp
        test_forwarded_launch_contract.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/app/forwarded_launch_contract.cpp
    )

    add_executable(hola_forwarded_launch_ipc_tests
        test_main.cpp
        test_forwarded_launch_ipc.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/app/forwarded_launch_contract.cpp
    )

    add_executable(hola_ide_tests
        test_main.cpp
        test_ide_deep.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/app/workspace_restore.cpp
    )

    add_executable(hola_render_device_backend_tests
        test_main.cpp
        test_render_device_backend.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_system.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_document.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_document_ext.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_document_io.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_workspace.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_production.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_catalog.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/render/device_backend_session.cpp
    )

    add_executable(hola_working_color_production_tests
        test_main.cpp
        test_working_color_production.cpp
        test_working_color_production_audit_focus.cpp
        working_color_pipeline_link_shim.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/colorscience/working_color_capability.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/colorscience/working_color_pipeline.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/colorscience/working_color_workflow.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/colorscience/working_color_workspace.cpp
        ${CMAKE_SOURCE_DIR}/src/hola/colorscience/working_color_production.cpp
    )

    target_include_directories(hola_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_runtime_workspace_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(test_img_document PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_forwarded_launch_contract_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_forwarded_launch_ipc_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_ide_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_render_device_backend_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_working_color_production_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_tests PRIVATE
        hola_core
        hola_algo
        hola_node
        hola_timeline
        hola_render
        hola_editing
        hola_effects
        hola_animation
        hola_audio
        hola_color
        hola_compositing
        hola_workflow
        hola_automation
        hola_media_fmt
        hola_img
        hola_colorscience
        hola_dsp
        hola_video
        hola_geo
        hola_rhi
        hola_expr
        hola_text
        hola_cv
        hola_diag
        hola_security
        hola_notebook
        hola_ml
        hola_simd
        hola_ai
        hola_scene3d
        hola_app
        hola_ofx
        hola_gpu
        hola_ui
    )

    target_link_libraries(hola_runtime_workspace_tests PRIVATE
        hola_ml
    )

    target_link_libraries(test_img_document PRIVATE
        hola_core
        hola_algo
        hola_expr
        hola_node
        hola_geo
        hola_img
    )

    target_link_libraries(hola_forwarded_launch_ipc_tests PRIVATE
        hola_core
    )

    target_link_libraries(hola_ide_tests PRIVATE
        hola_ide
        hola_notebook
        hola_animation
    )

    target_link_libraries(hola_render_device_backend_tests PRIVATE
        hola_core
        hola_node
        hola_automation
        hola_gpu
    )

    target_link_libraries(hola_working_color_production_tests PRIVATE
        hola_colorscience
        hola_node
        hola_automation
    )

    add_test(NAME hola_tests COMMAND hola_tests)
    add_test(NAME hola_render_device_backend_tests COMMAND hola_render_device_backend_tests)
    add_test(
        NAME hola_render_device_backend_audit_anchor
        COMMAND hola_render_device_backend_tests
                --filter
                render_device_backend_audit_versions_bind_non_creation_events_to_visible_anchor
    )
    add_test(NAME hola_runtime_workspace_tests COMMAND hola_runtime_workspace_tests)
    add_test(NAME test_img_document COMMAND test_img_document)
    add_test(NAME hola_forwarded_launch_contract_tests COMMAND hola_forwarded_launch_contract_tests)
    add_test(NAME hola_forwarded_launch_ipc_tests COMMAND hola_forwarded_launch_ipc_tests)
    add_test(NAME hola_ide_tests COMMAND hola_ide_tests)
    add_test(
        NAME hola_working_color_production_layout_updated_tests
        COMMAND hola_working_color_production_tests
                --filter
                working_color_replace_graph_layout_only_move_emits_layout_updated_audit
    )
    add_test(
        NAME hola_working_color_production_graph_updated_tests
        COMMAND hola_working_color_production_tests
                --filter
                working_color_replace_graph_non_layout_edit_emits_graph_updated_audit
    )
    add_test(
        NAME hola_working_color_production_audit_summary_tests
        COMMAND hola_working_color_production_tests
                --filter
                working_color_production_audit_summary_tracks_layout_updated_action_roundtrip
    )
    add_test(
        NAME hola_working_color_production_reference_semantics_tests
        COMMAND hola_working_color_production_tests
                --filter
                working_color_production_snapshot_roundtrip_preserves_reference_semantics_in_version_record
    )
endif()
