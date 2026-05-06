# hola_core - 零外部依赖的基础库
# 提供: 引用计数缓冲区、内存池、时间类型、信号槽、日志

if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    set(hola_core_sources
        types.h
        types.cpp
        status.h
        status.cpp
        semantic_version.h
        semantic_version.cpp
        stable_id.h
        stable_id.cpp
        rational.h
        rational.cpp
        signal.h
        cancel_token.h
        cancel_token.cpp
        json_writer.h
        json_writer.cpp
        json_reader.h
        json_reader.cpp
        file_io.h
        file_io.cpp
        # Path normalization support for AnimationProductionSession workspace entries.
        path_utils.h
        path_utils.cpp
        # Logging support used by LifecycleKernel diagnostics and persistence warnings.
        logger.h
        logger.cpp
        # Runtime config support required by LifecycleKernel session bootstrap state.
        config.h
        config.cpp
        # Service discovery state used by LifecycleKernel and LifecycleBridge.
        service_registry.h
        service_registry.cpp
        # Lifecycle kernel support for workspace entries, session facts, and module records.
        lifecycle_kernel.h
        lifecycle_kernel.cpp
        # Lifecycle bridge support used directly by AnimationProductionSession.
        lifecycle_bridge.h
        lifecycle_bridge.cpp
        type_meta.h
        type_meta.cpp
    )
else()
    set(hola_core_sources
        types.h
        types.cpp
        status.h
        status.cpp
        semantic_version.h
        semantic_version.cpp
        stable_id.h
        stable_id.cpp
        typed_id.h
        service_registry.h
        service_registry.cpp
        object_registry.h
        object_registry.cpp
        buffer.h
        buffer.cpp
        rational.h
        rational.cpp
        timecode.h
        timecode.cpp
        signal.h
        time_range.h
        time_range.cpp
        logger.h
        logger.cpp
        thread_pool.h
        thread_pool.cpp
        cancel_token.h
        cancel_token.cpp
        task_graph.h
        task_graph.cpp
        performance_monitor.h
        performance_monitor.cpp
        undo_system.h
        undo_system.cpp
        json_writer.h
        json_writer.cpp
        json_reader.h
        json_reader.cpp
        arena.h
        arena.cpp
        small_vector.h
        handle.h
        ring_buffer.h
        spsc_queue.h
        sparse_set.h
        string_utils.h
        string_utils.cpp
        path_utils.h
        path_utils.cpp
        config.h
        config.cpp
        file_io.h
        file_io.cpp
        lifecycle_kernel.h
        lifecycle_kernel.cpp
        lifecycle_bridge.h
        lifecycle_bridge.cpp
        launch_pipeline.h
        launch_pipeline.cpp
        asset_id.h
        asset_id.cpp
        cache_manager.h
        cache_manager.cpp
        type_meta.h
        type_meta.cpp
        feature_flags.h
        feature_flags.cpp
        metadata_db.h
        metadata_db.cpp
        async_task.h
        vfs.h
        vfs.cpp
        tiered_storage.h
        tiered_storage.cpp
        scalar_math.h
        scalar_math.cpp
        numeric_diff.h
        numeric_diff.cpp
        sparse_matrix.h
        sparse_matrix.cpp
        units.h
        byte_stream.h
        byte_stream.cpp
        media_metadata.h
        media_metadata.cpp
        exchange_package.h
        exchange_package.cpp
        audio_buffer.h
        audio_buffer.cpp
        spectrum.h
        spectrum.cpp
        source_separation.h
        source_separation.cpp
        video_frame.h
        video_frame.cpp
        frame_interp2.h
        frame_interp2.cpp
        subtitle_burn.h
        subtitle_burn.cpp
        font_parser.h
        font_parser.cpp
        text_style.h
        table_layout.h
        table_layout.cpp
    )
endif()

if(HOLA_FOCUSED_SMOKE_BUILD)
    list(REMOVE_ITEM hola_core_sources
        sparse_matrix.h
        sparse_matrix.cpp
        byte_stream.h
        byte_stream.cpp
        exchange_package.h
        exchange_package.cpp
        subtitle_burn.h
        subtitle_burn.cpp
    )
endif()

add_library(hola_core STATIC
    ${hola_core_sources}
)

target_include_directories(hola_core PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_compile_features(hola_core PUBLIC cxx_std_20)
