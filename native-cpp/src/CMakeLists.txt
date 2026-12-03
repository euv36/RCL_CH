add_library(camera_common STATIC
  common/atomic_file.cpp
  common/sha256.cpp
  common/json_config.cpp
  common/paths.cpp
  common/logging.cpp
  common/gate_store.cpp
  common/field_map.cpp
  common/cam_settings_config.cpp
  common/setup_control_protocol.cpp
)
target_link_libraries(camera_common PUBLIC camera_warnings)
target_include_directories(camera_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/common ${PROJECT_SOURCE_DIR}/third_party)

# M7A: shared, headless pose DTOs are header-only and available to M7B.
add_library(camera_robot_pose_types INTERFACE)
target_include_directories(camera_robot_pose_types INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/robot_pose
  ${CMAKE_CURRENT_SOURCE_DIR})

# First compiled M7A core slice. No camera device, OpenCV, IMU reader or wheel
# hardware dependency is introduced here.
add_library(camera_robot_pose STATIC
  robot_pose/field_geometry_profile.cpp
  robot_pose/field_geometry_profile_json.cpp
  robot_pose/field_geometry_profile_store.cpp
  robot_pose/robot_footprint.cpp
  robot_pose/boundary_clearance.cpp
  robot_pose/robot_setup_session.cpp
  robot_pose/camera_observation.cpp
  robot_pose/global_field_localizer.cpp
  robot_pose/global_localization_consensus.cpp
  robot_pose/imu_heading.cpp
  robot_pose/pose_estimator.cpp
  robot_pose/autonomous_pose_pipeline.cpp
  robot_pose/localization_lifecycle.cpp
  robot_pose/robot_pose_status_serializer.cpp
)
target_link_libraries(camera_robot_pose PUBLIC camera_robot_pose_types camera_common camera_warnings)
target_include_directories(camera_robot_pose PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/robot_pose
  ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(kCameraCppFieldGeometryProfileTest ../tests/robot_pose/field_geometry_profile_test.cpp)
target_link_libraries(kCameraCppFieldGeometryProfileTest PRIVATE camera_robot_pose)
add_test(NAME field_geometry_profile COMMAND kCameraCppFieldGeometryProfileTest)

add_executable(kCameraCppFieldGeometryProfileJsonTest ../tests/robot_pose/field_geometry_profile_json_test.cpp)
target_link_libraries(kCameraCppFieldGeometryProfileJsonTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME field_geometry_profile_json COMMAND kCameraCppFieldGeometryProfileJsonTest)

add_executable(kCameraCppFieldGeometryProfileStoreTest ../tests/robot_pose/field_geometry_profile_store_test.cpp)
target_link_libraries(kCameraCppFieldGeometryProfileStoreTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME field_geometry_profile_store COMMAND kCameraCppFieldGeometryProfileStoreTest)

add_executable(kCameraCppCameraObservationTest ../tests/robot_pose/camera_observation_test.cpp)
target_link_libraries(kCameraCppCameraObservationTest PRIVATE camera_robot_pose)
add_test(NAME camera_observation COMMAND kCameraCppCameraObservationTest)

add_executable(kCameraCppRobotPoseTypesTest ../tests/robot_pose/pose_types_test.cpp)
target_link_libraries(kCameraCppRobotPoseTypesTest PRIVATE camera_robot_pose_types camera_warnings)
add_test(NAME robot_pose_types COMMAND kCameraCppRobotPoseTypesTest)

add_executable(kCameraCppWheelOdometrySourceInterfaceTest ../tests/robot_pose/wheel_odometry_source_interface_test.cpp)
target_link_libraries(kCameraCppWheelOdometrySourceInterfaceTest PRIVATE camera_robot_pose_types camera_warnings)
add_test(NAME wheel_odometry_source_interface COMMAND kCameraCppWheelOdometrySourceInterfaceTest)

add_executable(kCameraCppRobotSetupSessionTest ../tests/robot_pose/robot_setup_session_test.cpp)
target_link_libraries(kCameraCppRobotSetupSessionTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME robot_setup_session COMMAND kCameraCppRobotSetupSessionTest)

add_executable(kCameraCppBoundaryClearanceTest ../tests/robot_pose/boundary_clearance_test.cpp)
target_link_libraries(kCameraCppBoundaryClearanceTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME boundary_clearance COMMAND kCameraCppBoundaryClearanceTest)

add_executable(kCameraCppGlobalFieldLocalizerTest ../tests/robot_pose/global_field_localizer_test.cpp)
target_link_libraries(kCameraCppGlobalFieldLocalizerTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME global_field_localizer COMMAND kCameraCppGlobalFieldLocalizerTest)

add_executable(kCameraCppImuHeadingTest ../tests/robot_pose/imu_heading_test.cpp)
target_link_libraries(kCameraCppImuHeadingTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME imu_heading COMMAND kCameraCppImuHeadingTest)

add_executable(kCameraCppPoseEstimatorTest ../tests/robot_pose/pose_estimator_test.cpp)
target_link_libraries(kCameraCppPoseEstimatorTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME pose_estimator COMMAND kCameraCppPoseEstimatorTest)

add_executable(kCameraCppGlobalLocalizationConsensusTest ../tests/robot_pose/global_localization_consensus_test.cpp)
target_link_libraries(kCameraCppGlobalLocalizationConsensusTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME global_localization_consensus COMMAND kCameraCppGlobalLocalizationConsensusTest)

add_executable(kCameraCppAutonomousPosePipelineTest ../tests/robot_pose/autonomous_pose_pipeline_test.cpp)
target_link_libraries(kCameraCppAutonomousPosePipelineTest PRIVATE camera_robot_pose camera_warnings)
add_test(NAME autonomous_pose_pipeline COMMAND kCameraCppAutonomousPosePipelineTest)

add_executable(kCameraCppLocalizationLifecycleTest ../tests/robot_pose/localization_lifecycle_test.cpp)
target_link_libraries(kCameraCppLocalizationLifecycleTest PRIVATE camera_robot_pose)
add_test(NAME localization_lifecycle COMMAND kCameraCppLocalizationLifecycleTest)

add_executable(kCameraCppRobotPoseStatusSerializerTest ../tests/robot_pose/robot_pose_status_serializer_test.cpp)
target_link_libraries(kCameraCppRobotPoseStatusSerializerTest PRIVATE camera_robot_pose)
add_test(NAME robot_pose_status_serializer COMMAND kCameraCppRobotPoseStatusSerializerTest)

add_library(camera_vision STATIC
  vision/distance.cpp
  vision/hsv_color.cpp
  vision/gate_cluster.cpp
)
target_link_libraries(camera_vision PUBLIC camera_common)
target_include_directories(camera_vision PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/vision ${CMAKE_CURRENT_SOURCE_DIR})

if(CAMERA_CPP_HAS_OPENCV)
add_library(camera_vision_cv STATIC vision/self_mask.cpp vision/tracking.cpp vision/calibration.cpp vision/lab_histogram.cpp)
target_link_libraries(camera_vision_cv PUBLIC camera_warnings camera_vision ${OpenCV_LIBS})
target_include_directories(camera_vision_cv PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/vision ${CMAKE_CURRENT_SOURCE_DIR} ${OpenCV_INCLUDE_DIRS})
endif()

add_executable(kCameraCppSmoke common/smoke.cpp)
target_link_libraries(kCameraCppSmoke PRIVATE camera_warnings)
add_test(NAME common_smoke_binary COMMAND kCameraCppSmoke)

add_executable(kCameraCppSha256Test ../tests/common/sha256_test.cpp)
target_link_libraries(kCameraCppSha256Test PRIVATE camera_common)
add_test(NAME sha256 COMMAND kCameraCppSha256Test)

add_executable(kCameraCppAtomicFileTest ../tests/common/atomic_file_test.cpp)
target_link_libraries(kCameraCppAtomicFileTest PRIVATE camera_common)
add_test(NAME atomic_file COMMAND kCameraCppAtomicFileTest)

add_executable(kCameraCppJsonConfigTest ../tests/common/json_config_test.cpp)
target_link_libraries(kCameraCppJsonConfigTest PRIVATE camera_common)
add_test(NAME json_config COMMAND kCameraCppJsonConfigTest)

if(CAMERA_CPP_HAS_OPENCV)
add_executable(kCameraCppCaptureConfigTest ../tests/pi_camera/capture_config_test.cpp)
add_executable(kCameraCppDownscaleReuseTest ../tests/pi_camera/downscale_reuse_test.cpp)
add_library(camera_pi_camera STATIC
  pi_camera/v4l2_capture.cpp
  pi_camera/camera_engine.cpp
)
target_link_libraries(camera_pi_camera PUBLIC camera_vision_cv ${OpenCV_LIBS} camera_warnings)
target_include_directories(camera_pi_camera PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/pi_camera ${CMAKE_CURRENT_SOURCE_DIR} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(kCameraCppCaptureConfigTest PRIVATE camera_pi_camera)
add_test(NAME capture_config COMMAND kCameraCppCaptureConfigTest)
target_link_libraries(kCameraCppDownscaleReuseTest PRIVATE camera_pi_camera)
add_test(NAME downscale_reuse COMMAND kCameraCppDownscaleReuseTest)

# Headless-проба локальной камеры: собирается, но не регистрируется в ctest,
# потому что требует реального USB-устройства и не должна падать в CI без него.
add_executable(local_camera_probe ../tools/local_camera_probe.cpp)
target_link_libraries(local_camera_probe PRIVATE camera_pi_camera)

if(CAMERA_CPP_HAS_LAPTOP_DEPS)
add_executable(local_camera_preview ../tools/local_camera_preview.cpp)
target_link_libraries(local_camera_preview PRIVATE camera_pi_camera camera_laptop_preview ${_camera_cpp_sdl2_target})
target_include_directories(local_camera_preview PRIVATE ${SDL2_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR})
endif()
endif()

add_library(camera_pi_logic STATIC
  pi_camera/status_builder.cpp
  pi_camera/cam_settings.cpp
  pi_camera/serial_link.cpp
  pi_camera/performance_metrics.cpp
)
target_link_libraries(camera_pi_logic PUBLIC camera_common camera_robot_pose)
target_include_directories(camera_pi_logic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/pi_camera ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/common ${PROJECT_SOURCE_DIR}/third_party)

add_executable(kCameraCppStatusBuilderTest ../tests/pi_camera/status_builder_test.cpp)
target_link_libraries(kCameraCppStatusBuilderTest PRIVATE camera_pi_logic)
add_test(NAME status_builder COMMAND kCameraCppStatusBuilderTest)

add_executable(kCameraCppCamSettingsTest ../tests/pi_camera/cam_settings_test.cpp)
target_link_libraries(kCameraCppCamSettingsTest PRIVATE camera_pi_logic)
add_test(NAME cam_settings COMMAND kCameraCppCamSettingsTest)

add_executable(kCameraCppSerialLinkTest ../tests/pi_camera/serial_link_test.cpp)
target_link_libraries(kCameraCppSerialLinkTest PRIVATE camera_pi_logic)
add_test(NAME serial_link COMMAND kCameraCppSerialLinkTest)

add_executable(kCameraCppPerformanceMetricsTest ../tests/pi_camera/performance_metrics_test.cpp)
target_link_libraries(kCameraCppPerformanceMetricsTest PRIVATE camera_pi_logic)
add_test(NAME performance_metrics COMMAND kCameraCppPerformanceMetricsTest)

if(CAMERA_CPP_HAS_ZMQ)
add_library(camera_pi_zmq STATIC
  pi_camera/color_listener.cpp
)
target_link_libraries(camera_pi_zmq PUBLIC camera_pi_logic camera_common Threads::Threads ${ZMQ_LIBRARIES})
target_include_directories(camera_pi_zmq PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/pi_camera ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/common ${PROJECT_SOURCE_DIR}/third_party ${ZMQ_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIR})

add_library(camera_laptop_publish STATIC laptop/gate_publisher.cpp)
target_link_libraries(camera_laptop_publish PUBLIC camera_warnings camera_common ${ZMQ_LIBRARIES})
target_include_directories(camera_laptop_publish PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  ${ZMQ_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIR})

add_executable(kCameraCppGatePublisherTest ../tests/laptop/gate_publisher_test.cpp)
target_link_libraries(kCameraCppGatePublisherTest PRIVATE camera_laptop_publish)
add_test(NAME gate_publisher COMMAND kCameraCppGatePublisherTest)

add_executable(kCameraCppColorListenerTest ../tests/pi_camera/color_listener_test.cpp)
target_link_libraries(kCameraCppColorListenerTest PRIVATE camera_pi_zmq)
add_test(NAME color_listener COMMAND kCameraCppColorListenerTest)
endif()

if(CAMERA_CPP_HAS_OPENCV AND CAMERA_CPP_HAS_ZMQ)
add_executable(camera_service pi_camera/service_main.cpp)
target_link_libraries(camera_service PRIVATE camera_pi_camera camera_pi_zmq camera_pi_logic camera_common Threads::Threads ${OpenCV_LIBS} ${ZMQ_LIBRARIES})
target_include_directories(camera_service PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/common ${CMAKE_CURRENT_SOURCE_DIR}/pi_camera ${PROJECT_SOURCE_DIR}/third_party ${OpenCV_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIR})

add_executable(kCameraCppPiZmqLoopbackTest ../tests/integration/pi_zmq_loopback_test.cpp)
target_link_libraries(kCameraCppPiZmqLoopbackTest PRIVATE camera_common Threads::Threads ${ZMQ_LIBRARIES})
target_include_directories(kCameraCppPiZmqLoopbackTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/common ${PROJECT_SOURCE_DIR}/third_party ${ZMQ_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIR})
target_compile_definitions(kCameraCppPiZmqLoopbackTest PRIVATE CAMERA_SERVICE_PATH="$<TARGET_FILE:camera_service>")
add_test(NAME pi_zmq_loopback COMMAND kCameraCppPiZmqLoopbackTest)
endif()

add_executable(kCameraCppGateStoreTest ../tests/common/gate_store_test.cpp)
target_link_libraries(kCameraCppGateStoreTest PRIVATE camera_common)
add_test(NAME gate_store COMMAND kCameraCppGateStoreTest)

add_executable(kCameraCppFieldMapTest ../tests/common/field_map_test.cpp)
target_link_libraries(kCameraCppFieldMapTest PRIVATE camera_common)
add_test(NAME field_map COMMAND kCameraCppFieldMapTest)

add_executable(kCameraCppCamSettingsConfigTest ../tests/common/cam_settings_config_test.cpp)
target_link_libraries(kCameraCppCamSettingsConfigTest PRIVATE camera_common)
add_test(NAME cam_settings_config COMMAND kCameraCppCamSettingsConfigTest)

add_executable(kCameraCppSetupControlProtocolTest ../tests/common/setup_control_protocol_test.cpp)
target_link_libraries(kCameraCppSetupControlProtocolTest PRIVATE camera_common camera_warnings)
add_test(NAME setup_control_protocol COMMAND kCameraCppSetupControlProtocolTest)

add_executable(kCameraCppHsvColorTest ../tests/vision/hsv_color_test.cpp)
target_link_libraries(kCameraCppHsvColorTest PRIVATE camera_vision)
add_test(NAME hsv_color COMMAND kCameraCppHsvColorTest)

add_executable(kCameraCppGateClusterTest ../tests/vision/gate_cluster_test.cpp)
target_link_libraries(kCameraCppGateClusterTest PRIVATE camera_vision)
add_test(NAME gate_cluster COMMAND kCameraCppGateClusterTest)

add_executable(kCameraCppDistanceTest ../tests/vision/distance_test.cpp)
target_link_libraries(kCameraCppDistanceTest PRIVATE camera_vision)
add_test(NAME distance COMMAND kCameraCppDistanceTest)

if(CAMERA_CPP_HAS_OPENCV)
add_executable(kCameraCppSelfMaskTest ../tests/vision/self_mask_test.cpp)
target_link_libraries(kCameraCppSelfMaskTest PRIVATE camera_vision_cv)
add_test(NAME self_mask COMMAND kCameraCppSelfMaskTest)

add_executable(kCameraCppLabHistogramTest ../tests/vision/lab_histogram_test.cpp)
target_link_libraries(kCameraCppLabHistogramTest PRIVATE camera_vision_cv)
add_test(NAME lab_histogram COMMAND kCameraCppLabHistogramTest)

add_executable(kCameraCppTrackingTest ../tests/vision/tracking_test.cpp)
target_link_libraries(kCameraCppTrackingTest PRIVATE camera_vision_cv)
target_compile_definitions(kCameraCppTrackingTest PRIVATE
  CAMERA_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data")
add_test(NAME tracking COMMAND kCameraCppTrackingTest)
endif()

add_executable(kCameraCppParityRunner ../tests/parity/parity_runner.cpp)
target_link_libraries(kCameraCppParityRunner PRIVATE camera_vision)
add_test(NAME hsv_parity COMMAND kCameraCppParityRunner)

add_executable(kCameraCppClusterParity ../tests/parity/cluster_parity.cpp)
target_link_libraries(kCameraCppClusterParity PRIVATE camera_vision)
add_test(NAME cluster_parity COMMAND kCameraCppClusterParity)

add_executable(kCameraCppSmokeTest ../tests/common/smoke_test.cpp)
target_link_libraries(kCameraCppSmokeTest PRIVATE camera_warnings)
add_test(NAME common_smoke COMMAND kCameraCppSmokeTest)

add_library(camera_laptop_core STATIC
  laptop/state.cpp
  laptop/source_controller.cpp
  laptop/clipboard_text.cpp
  laptop/panels.cpp
  laptop/help_ru.cpp
  laptop/radar_panel.cpp
  laptop/field_map_model.cpp
  laptop/field_map_layout.cpp
  laptop/cam_settings_panel.cpp
  laptop/theme.cpp
  laptop/gate_status.cpp
)
target_include_directories(camera_laptop_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/laptop ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(camera_laptop_core PUBLIC camera_warnings camera_robot_pose camera_robot_pose_types)

add_executable(kCameraCppClipboardTest ../tests/laptop/clipboard_test.cpp)
target_link_libraries(kCameraCppClipboardTest PRIVATE camera_laptop_core)
add_test(NAME clipboard COMMAND kCameraCppClipboardTest)

add_executable(kCameraCppSourceControllerTest ../tests/laptop/source_controller_test.cpp)
target_link_libraries(kCameraCppSourceControllerTest PRIVATE camera_laptop_core)
add_test(NAME source_controller COMMAND kCameraCppSourceControllerTest)

add_executable(kCameraCppHelpRuTest ../tests/laptop/help_ru_test.cpp)
target_link_libraries(kCameraCppHelpRuTest PRIVATE camera_laptop_core)
add_test(NAME help_ru COMMAND kCameraCppHelpRuTest)

add_executable(kCameraCppGateStatusTest ../tests/laptop/gate_status_test.cpp)
target_link_libraries(kCameraCppGateStatusTest PRIVATE camera_laptop_core)
add_test(NAME gate_status COMMAND kCameraCppGateStatusTest)

add_library(camera_laptop_status STATIC laptop/status_panel_client.cpp laptop/robot_pose_status_parser.cpp laptop/ui_status.cpp)
target_link_libraries(camera_laptop_status PUBLIC camera_warnings camera_common camera_robot_pose_types)
target_include_directories(camera_laptop_status PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(kCameraCppStatusPanelClientTest ../tests/laptop/status_panel_client_test.cpp)
target_link_libraries(kCameraCppStatusPanelClientTest PRIVATE camera_laptop_status camera_robot_pose)
add_test(NAME status_panel_client COMMAND kCameraCppStatusPanelClientTest)

add_executable(kCameraCppRobotPoseStatusParserTest ../tests/laptop/robot_pose_status_parser_test.cpp)
target_link_libraries(kCameraCppRobotPoseStatusParserTest PRIVATE camera_laptop_status camera_robot_pose)
add_test(NAME robot_pose_status_parser COMMAND kCameraCppRobotPoseStatusParserTest)

add_executable(kCameraCppFieldMapModelTest ../tests/laptop/field_map_model_test.cpp)
target_link_libraries(kCameraCppFieldMapModelTest PRIVATE camera_laptop_core)
add_test(NAME field_map_model COMMAND kCameraCppFieldMapModelTest)

add_executable(kCameraCppFieldMapLayoutTest ../tests/laptop/field_map_layout_test.cpp)
target_link_libraries(kCameraCppFieldMapLayoutTest PRIVATE camera_laptop_core)
add_test(NAME field_map_layout COMMAND kCameraCppFieldMapLayoutTest)

add_library(camera_laptop_record_options STATIC laptop/record_options.cpp)
target_link_libraries(camera_laptop_record_options PUBLIC camera_warnings)
target_include_directories(camera_laptop_record_options PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(kCameraCppCameraRecordOptionsTest ../tests/laptop/camera_record_test.cpp)
target_link_libraries(kCameraCppCameraRecordOptionsTest PRIVATE camera_laptop_record_options)
add_test(NAME camera_record_options COMMAND kCameraCppCameraRecordOptionsTest)

if(CAMERA_CPP_HAS_OPENCV)
add_library(camera_laptop_hsv STATIC laptop/hsv_panel.cpp)
target_link_libraries(camera_laptop_hsv PUBLIC camera_laptop_core ${OpenCV_LIBS})
target_include_directories(camera_laptop_hsv PUBLIC ${OpenCV_INCLUDE_DIRS})

add_executable(kCameraCppHsvPanelTest ../tests/laptop/hsv_panel_test.cpp)
target_link_libraries(kCameraCppHsvPanelTest PRIVATE camera_laptop_hsv)
add_test(NAME hsv_panel COMMAND kCameraCppHsvPanelTest)

add_library(camera_laptop_widgets STATIC laptop/cv_widgets.cpp)
target_link_libraries(camera_laptop_widgets PUBLIC camera_warnings camera_laptop_core ${OpenCV_LIBS})
target_include_directories(camera_laptop_widgets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  ${OpenCV_INCLUDE_DIRS})

add_executable(kCameraCppCvWidgetsTest ../tests/laptop/cv_widgets_test.cpp)
target_link_libraries(kCameraCppCvWidgetsTest PRIVATE camera_laptop_widgets)
add_test(NAME cv_widgets COMMAND kCameraCppCvWidgetsTest)

add_library(camera_laptop_preview STATIC laptop/preview_support.cpp laptop/gate_sampling.cpp)
target_link_libraries(camera_laptop_preview PUBLIC camera_laptop_core camera_vision ${OpenCV_LIBS})
target_include_directories(camera_laptop_preview PUBLIC ${OpenCV_INCLUDE_DIRS})

add_executable(kCameraCppPreviewSupportTest ../tests/laptop/preview_support_test.cpp)
target_link_libraries(kCameraCppPreviewSupportTest PRIVATE camera_laptop_preview)
add_test(NAME preview_support COMMAND kCameraCppPreviewSupportTest)

add_executable(kCameraCppGateSamplingTest ../tests/laptop/gate_sampling_test.cpp)
target_link_libraries(kCameraCppGateSamplingTest PRIVATE camera_laptop_preview)
add_test(NAME gate_sampling COMMAND kCameraCppGateSamplingTest)

add_library(camera_laptop_record_writer STATIC laptop/record_writer.cpp)
target_link_libraries(camera_laptop_record_writer PUBLIC camera_warnings ${OpenCV_LIBS})
target_include_directories(camera_laptop_record_writer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  ${OpenCV_INCLUDE_DIRS})

add_executable(kCameraCppRecordWriterTest ../tests/laptop/record_writer_test.cpp)
target_link_libraries(kCameraCppRecordWriterTest PRIVATE camera_laptop_record_writer)
add_test(NAME record_writer COMMAND kCameraCppRecordWriterTest)
endif()

if(CAMERA_CPP_HAS_OPENCV)
add_library(camera_laptop_field_map_view STATIC laptop/field_map_view.cpp)
target_link_libraries(camera_laptop_field_map_view PUBLIC camera_warnings camera_laptop_core ${OpenCV_LIBS})
target_include_directories(camera_laptop_field_map_view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/laptop ${CMAKE_CURRENT_SOURCE_DIR} ${OpenCV_INCLUDE_DIRS})
add_executable(kCameraCppFieldMapViewTest ../tests/laptop/field_map_view_test.cpp)
target_link_libraries(kCameraCppFieldMapViewTest PRIVATE camera_laptop_field_map_view)
add_test(NAME field_map_view COMMAND kCameraCppFieldMapViewTest)
endif()

if(CAMERA_CPP_HAS_OPENCV AND CAMERA_CPP_HAS_ZMQ)
add_library(camera_laptop_video STATIC laptop/pi_video_client.cpp)
target_link_libraries(camera_laptop_video PUBLIC camera_warnings ${OpenCV_LIBS} ${ZMQ_LIBRARIES})
target_include_directories(camera_laptop_video PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  ${OpenCV_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIR})

add_executable(kCameraCppPiVideoClientTest ../tests/laptop/pi_video_client_test.cpp)
target_link_libraries(kCameraCppPiVideoClientTest PRIVATE camera_laptop_video)
add_test(NAME pi_video_client COMMAND kCameraCppPiVideoClientTest)

add_library(camera_laptop_app STATIC laptop/opencv_app.cpp)
target_link_libraries(camera_laptop_app PUBLIC camera_warnings camera_laptop_core
  camera_laptop_widgets camera_laptop_hsv camera_laptop_preview camera_laptop_video
  camera_laptop_status camera_laptop_publish camera_laptop_field_map_view camera_vision_cv camera_vision camera_common
  ${OpenCV_LIBS} ${ZMQ_LIBRARIES})
target_include_directories(camera_laptop_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/common ${CMAKE_CURRENT_SOURCE_DIR}/vision
  ${OpenCV_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIRS} ${ZMQ_INCLUDE_DIR})

add_executable(camera_ui laptop/opencv_main.cpp)
target_link_libraries(camera_ui PRIVATE camera_laptop_app Threads::Threads)

add_executable(camera_record laptop/camera_record.cpp)
target_link_libraries(camera_record PRIVATE camera_laptop_record_options
  camera_laptop_record_writer camera_laptop_video Threads::Threads)

add_executable(kCameraCppOpenCVAppTest ../tests/laptop/opencv_app_test.cpp)
target_link_libraries(kCameraCppOpenCVAppTest PRIVATE camera_laptop_app)
add_test(NAME opencv_app COMMAND kCameraCppOpenCVAppTest)
endif()

add_executable(kCameraCppLayoutSmokeTest ../tests/laptop/layout_smoke_test.cpp)
target_link_libraries(kCameraCppLayoutSmokeTest PRIVATE camera_laptop_core)
add_test(NAME layout_smoke COMMAND kCameraCppLayoutSmokeTest)

add_executable(kCameraCppRadarPanelTest ../tests/laptop/radar_panel_test.cpp)
target_link_libraries(kCameraCppRadarPanelTest PRIVATE camera_laptop_core)
add_test(NAME radar_panel COMMAND kCameraCppRadarPanelTest)

add_executable(kCameraCppCamSettingsPanelTest ../tests/laptop/cam_settings_panel_test.cpp)
target_link_libraries(kCameraCppCamSettingsPanelTest PRIVATE camera_laptop_core)
add_test(NAME cam_settings_panel COMMAND kCameraCppCamSettingsPanelTest)

add_executable(kCameraCppThemeTest ../tests/laptop/theme_test.cpp)
target_link_libraries(kCameraCppThemeTest PRIVATE camera_laptop_core)
add_test(NAME theme COMMAND kCameraCppThemeTest)

if(CAMERA_CPP_HAS_LAPTOP_DEPS AND TARGET camera_imgui)
  add_executable(camera_laptop_ui
    laptop/main.cpp
    laptop/app.cpp
    laptop/widgets.cpp
    laptop/clipboard.cpp
  )
  target_link_libraries(camera_laptop_ui PRIVATE camera_laptop_core camera_common camera_imgui)
  target_include_directories(camera_laptop_ui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/laptop
    ${SDL2_INCLUDE_DIRS}
  )
  if(CAMERA_CPP_HAS_ZMQ)
    target_compile_definitions(camera_laptop_ui PRIVATE CAMERA_CPP_HAS_ZMQ=1)
    target_include_directories(camera_laptop_ui PRIVATE ${ZMQ_INCLUDE_DIRS})
    target_link_libraries(camera_laptop_ui PRIVATE ${ZMQ_LIBRARIES})
  endif()
endif()
