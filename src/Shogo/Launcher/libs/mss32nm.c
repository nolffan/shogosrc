/* Import library source for Miles' mss32.dll, as Shogo.exe links it.
 *
 * Shogo.exe imports the decorated names of Miles (_AIL_startup@0 and so
 * on), with the hints of the MSS32.DLL of Blood II Nightmares (1999-02-03;
 * hint 0x109 for _AIL_startup@0). The hint of a name is its index in the
 * export name table of that DLL. Thus Monolith linked the import library
 * of the Miles SDK of that time. RAD made that library with LINK, when it
 * linked mss32.dll: a long-format library (one object for each import)
 * with no @comp.id.
 *
 * This file gives the same library. It has one empty function for each
 * export of that DLL, in the order of its export name table (295 names).
 * build/build.mk compiles it and links it as mss32.dll with LINK of VC5
 * RTM (msvc-5.00-7022, no @comp.id). LINK writes mss32.lib beside the DLL.
 * A __stdcall function with N bytes of arguments exports as _name@N; a
 * __cdecl function exports as its name without the underscore. Only the
 * names, their order and the calling conventions are important. The
 * bodies and the argument types are not.
 *
 * Shogo.exe links only this mss32.lib (Launcher.dsp). The Rich header and
 * the e_lfanew of the image are then those of retail (progress/COMPILERS.md).
 */

__declspec(dllexport) void AIL_debug_printf(void) {}
__declspec(dllexport) void AIL_sprintf(void) {}
__declspec(dllexport) void DLSClose(void) {}
__declspec(dllexport) void DLSCompactMemory(void) {}
__declspec(dllexport) void DLSGetInfo(void) {}
__declspec(dllexport) void DLSLoadFile(void) {}
__declspec(dllexport) void DLSLoadMemFile(void) {}
__declspec(dllexport) void DLSMSSOpen(void) {}
__declspec(dllexport) void DLSSetAttribute(void) {}
__declspec(dllexport) void DLSUnloadAll(void) {}
__declspec(dllexport) void DLSUnloadFile(void) {}
__declspec(dllexport) void RIB_alloc_provider_handle(void) {}
__declspec(dllexport) void RIB_enumerate_interface(void) {}
__declspec(dllexport) void RIB_error(void) {}
__declspec(dllexport) void RIB_find_file_provider(void) {}
__declspec(dllexport) void RIB_free_provider_handle(void) {}
__declspec(dllexport) void RIB_free_provider_library(void) {}
__declspec(dllexport) void RIB_load_provider_library(void) {}
__declspec(dllexport) void RIB_register_interface(void) {}
__declspec(dllexport) void RIB_request_interface(void) {}
__declspec(dllexport) void RIB_request_interface_entry(void) {}
__declspec(dllexport) void RIB_type_string(void) {}
__declspec(dllexport) void RIB_unregister_interface(void) {}
__declspec(dllexport) void __stdcall AIL_3D_auto_update_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_3D_orientation(int a0, int a1, int a2, int a3, int a4, int a5, int a6) {}
__declspec(dllexport) void __stdcall AIL_3D_position(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_3D_provider_attribute(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_attribute(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_distances(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_length(int a0) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_loop_count(int a0) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_offset(int a0) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_playback_rate(int a0) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_status(int a0) {}
__declspec(dllexport) void __stdcall AIL_3D_sample_volume(int a0) {}
__declspec(dllexport) void __stdcall AIL_3D_update_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_3D_user_data(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_3D_velocity(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_DLS_close(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_DLS_compact(int a0) {}
__declspec(dllexport) void __stdcall AIL_DLS_get_info(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_DLS_get_reverb(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_DLS_load_file(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_DLS_load_memory(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_DLS_open(int a0, int a1, int a2, int a3, int a4, int a5, int a6) {}
__declspec(dllexport) void __stdcall AIL_DLS_set_reverb(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_DLS_unload(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_HWND(void) {}
__declspec(dllexport) void __stdcall AIL_MIDI_handle_reacquire(int a0) {}
__declspec(dllexport) void __stdcall AIL_MIDI_handle_release(int a0) {}
__declspec(dllexport) void __stdcall AIL_MIDI_to_XMI(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_MMX_available(void) {}
__declspec(dllexport) void __stdcall AIL_WAV_file_write(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_WAV_info(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_XMIDI_master_volume(int a0) {}
__declspec(dllexport) void __stdcall AIL_active_3D_sample_count(int a0) {}
__declspec(dllexport) void __stdcall AIL_active_sample_count(int a0) {}
__declspec(dllexport) void __stdcall AIL_active_sequence_count(int a0) {}
__declspec(dllexport) void __stdcall AIL_allocate_3D_sample_handle(int a0) {}
__declspec(dllexport) void __stdcall AIL_allocate_file_sample(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_allocate_sample_handle(int a0) {}
__declspec(dllexport) void __stdcall AIL_allocate_sequence_handle(int a0) {}
__declspec(dllexport) void __stdcall AIL_auto_service_stream(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_background(void) {}
__declspec(dllexport) void __stdcall AIL_branch_index(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_channel_notes(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_close_3D_listener(int a0) {}
__declspec(dllexport) void __stdcall AIL_close_3D_object(int a0) {}
__declspec(dllexport) void __stdcall AIL_close_3D_provider(int a0) {}
__declspec(dllexport) void __stdcall AIL_close_stream(int a0) {}
__declspec(dllexport) void __stdcall AIL_compress_ADPCM(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_compress_ASI(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_compress_DLS(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_controller_value(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_create_wave_synthesizer(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_decompress_ADPCM(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_decompress_ASI(int a0, int a1, int a2, int a3, int a4, int a5) {}
__declspec(dllexport) void __stdcall AIL_delay(int a0) {}
__declspec(dllexport) void __stdcall AIL_destroy_wave_synthesizer(int a0) {}
__declspec(dllexport) void __stdcall AIL_digital_CPU_percent(int a0) {}
__declspec(dllexport) void __stdcall AIL_digital_configuration(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_digital_handle_reacquire(int a0) {}
__declspec(dllexport) void __stdcall AIL_digital_handle_release(int a0) {}
__declspec(dllexport) void __stdcall AIL_digital_master_volume(int a0) {}
__declspec(dllexport) void __stdcall AIL_end_3D_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_end_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_end_sequence(int a0) {}
__declspec(dllexport) void __stdcall AIL_enumerate_3D_provider_attributes(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_enumerate_3D_providers(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_enumerate_3D_sample_attributes(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_extract_DLS(int a0, int a1, int a2, int a3, int a4, int a5, int a6) {}
__declspec(dllexport) void __stdcall AIL_file_error(void) {}
__declspec(dllexport) void __stdcall AIL_file_read(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_file_size(int a0) {}
__declspec(dllexport) void __stdcall AIL_file_type(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_file_write(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_filter_DLS_with_XMI(int a0, int a1, int a2, int a3, int a4, int a5) {}
__declspec(dllexport) void __stdcall AIL_find_DLS(int a0, int a1, int a2, int a3, int a4, int a5) {}
__declspec(dllexport) void __stdcall AIL_get_DirectSound_info(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_get_preference(int a0) {}
__declspec(dllexport) void __stdcall AIL_init_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_init_sequence(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_last_error(void) {}
__declspec(dllexport) void __stdcall AIL_list_DLS(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_list_MIDI(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_load_sample_buffer(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_lock(void) {}
__declspec(dllexport) void __stdcall AIL_lock_channel(int a0) {}
__declspec(dllexport) void __stdcall AIL_map_sequence_channel(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_mem_alloc_lock(int a0) {}
__declspec(dllexport) void __stdcall AIL_mem_free_lock(int a0) {}
__declspec(dllexport) void __stdcall AIL_merge_DLS_with_XMI(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_midiOutClose(int a0) {}
__declspec(dllexport) void __stdcall AIL_midiOutOpen(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_minimum_sample_buffer_size(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_ms_count(void) {}
__declspec(dllexport) void __stdcall AIL_open_3D_listener(int a0) {}
__declspec(dllexport) void __stdcall AIL_open_3D_object(int a0) {}
__declspec(dllexport) void __stdcall AIL_open_3D_provider(int a0) {}
__declspec(dllexport) void __stdcall AIL_open_stream(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_pause_stream(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_primary_digital_driver(int a0) {}
__declspec(dllexport) void __stdcall AIL_process_digital_audio(int a0, int a1, int a2, int a3, int a4, int a5) {}
__declspec(dllexport) void __stdcall AIL_quick_copy(int a0) {}
__declspec(dllexport) void __stdcall AIL_quick_halt(int a0) {}
__declspec(dllexport) void __stdcall AIL_quick_handles(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_quick_load(int a0) {}
__declspec(dllexport) void __stdcall AIL_quick_load_and_play(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_quick_load_mem(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_quick_ms_length(int a0) {}
__declspec(dllexport) void __stdcall AIL_quick_ms_position(int a0) {}
__declspec(dllexport) void __stdcall AIL_quick_play(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_quick_set_ms_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_quick_set_reverb(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_quick_set_speed(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_quick_set_volume(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_quick_shutdown(void) {}
__declspec(dllexport) void __stdcall AIL_quick_startup(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_quick_status(int a0) {}
__declspec(dllexport) void __stdcall AIL_quick_type(int a0) {}
__declspec(dllexport) void __stdcall AIL_quick_unload(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_close(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_eject(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_id(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_open(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_open_drive(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_pause(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_play(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_redbook_position(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_resume(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_retract(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_set_volume(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_redbook_status(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_stop(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_track(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_track_info(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_redbook_tracks(int a0) {}
__declspec(dllexport) void __stdcall AIL_redbook_volume(int a0) {}
__declspec(dllexport) void __stdcall AIL_register_EOB_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_EOF_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_EOS_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_ICA_array(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_SOB_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_beat_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_event_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_prefix_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_sequence_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_stream_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_timbre_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_register_timer(int a0) {}
__declspec(dllexport) void __stdcall AIL_register_trigger_callback(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_release_3D_sample_handle(int a0) {}
__declspec(dllexport) void __stdcall AIL_release_all_timers(void) {}
__declspec(dllexport) void __stdcall AIL_release_channel(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_release_sample_handle(int a0) {}
__declspec(dllexport) void __stdcall AIL_release_sequence_handle(int a0) {}
__declspec(dllexport) void __stdcall AIL_release_timer_handle(int a0) {}
__declspec(dllexport) void __stdcall AIL_resume_3D_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_resume_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_resume_sequence(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_buffer_info(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_sample_buffer_ready(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_granularity(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_loop_count(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_ms_position(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_sample_pan(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_playback_rate(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_position(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_reverb(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_sample_status(int a0) {}
__declspec(dllexport) void __stdcall AIL_sample_user_data(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_sample_volume(int a0) {}
__declspec(dllexport) void __stdcall AIL_send_channel_voice_message(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_send_sysex_message(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_sequence_loop_count(int a0) {}
__declspec(dllexport) void __stdcall AIL_sequence_ms_position(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_sequence_position(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_sequence_status(int a0) {}
__declspec(dllexport) void __stdcall AIL_sequence_tempo(int a0) {}
__declspec(dllexport) void __stdcall AIL_sequence_user_data(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_sequence_volume(int a0) {}
__declspec(dllexport) void __stdcall AIL_serve(void) {}
__declspec(dllexport) void __stdcall AIL_service_stream(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_3D_orientation(int a0, int a1, int a2, int a3, int a4, int a5, int a6) {}
__declspec(dllexport) void __stdcall AIL_set_3D_position(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_set_3D_provider_preference(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_distances(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_file(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_info(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_loop_block(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_loop_count(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_offset(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_playback_rate(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_preference(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_3D_sample_volume(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_3D_user_data(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_3D_velocity(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_set_3D_velocity_vector(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_set_DirectSound_HWND(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_XMIDI_master_volume(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_digital_driver_processor(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_digital_master_volume(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_direct_buffer_control(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_error(int a0) {}
__declspec(dllexport) void __stdcall AIL_set_named_sample_file(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_set_preference(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sample_address(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sample_adpcm_block_size(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sample_file(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sample_loop_block(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sample_loop_count(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sample_ms_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sample_pan(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sample_playback_rate(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sample_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sample_processor(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sample_reverb(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_set_sample_type(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sample_user_data(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sample_volume(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sequence_loop_count(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sequence_ms_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_sequence_tempo(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sequence_user_data(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_sequence_volume(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_stream_loop_count(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_stream_ms_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_stream_pan(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_stream_playback_rate(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_stream_position(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_stream_reverb(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_set_stream_user_data(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_set_stream_volume(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_timer_divisor(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_timer_frequency(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_timer_period(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_set_timer_user(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_shutdown(void) {}
__declspec(dllexport) void __stdcall AIL_size_processed_digital_audio(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_start_3D_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_start_all_timers(void) {}
__declspec(dllexport) void __stdcall AIL_start_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_start_sequence(int a0) {}
__declspec(dllexport) void __stdcall AIL_start_stream(int a0) {}
__declspec(dllexport) void __stdcall AIL_start_timer(int a0) {}
__declspec(dllexport) void __stdcall AIL_startup(void) {}
__declspec(dllexport) void __stdcall AIL_stop_3D_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_stop_all_timers(void) {}
__declspec(dllexport) void __stdcall AIL_stop_sample(int a0) {}
__declspec(dllexport) void __stdcall AIL_stop_sequence(int a0) {}
__declspec(dllexport) void __stdcall AIL_stop_timer(int a0) {}
__declspec(dllexport) void __stdcall AIL_stream_info(int a0, int a1, int a2, int a3, int a4) {}
__declspec(dllexport) void __stdcall AIL_stream_loop_count(int a0) {}
__declspec(dllexport) void __stdcall AIL_stream_ms_position(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall AIL_stream_pan(int a0) {}
__declspec(dllexport) void __stdcall AIL_stream_playback_rate(int a0) {}
__declspec(dllexport) void __stdcall AIL_stream_position(int a0) {}
__declspec(dllexport) void __stdcall AIL_stream_reverb(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall AIL_stream_status(int a0) {}
__declspec(dllexport) void __stdcall AIL_stream_user_data(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_stream_volume(int a0) {}
__declspec(dllexport) void __stdcall AIL_true_sequence_channel(int a0, int a1) {}
__declspec(dllexport) void __stdcall AIL_unlock(void) {}
__declspec(dllexport) void __stdcall AIL_us_count(void) {}
__declspec(dllexport) void __stdcall AIL_waveOutClose(int a0) {}
__declspec(dllexport) void __stdcall AIL_waveOutOpen(int a0, int a1, int a2, int a3) {}
__declspec(dllexport) void __stdcall DLSMSSGetCPU(int a0) {}
__declspec(dllexport) void __stdcall DllMain(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall RIB_enumerate_providers(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall RIB_load_application_providers(int a0) {}
__declspec(dllexport) void __stdcall RIB_provider_library_handle(void) {}
__declspec(dllexport) void __stdcall RIB_provider_system_data(int a0, int a1) {}
__declspec(dllexport) void __stdcall RIB_provider_user_data(int a0, int a1) {}
__declspec(dllexport) void __stdcall RIB_set_provider_system_data(int a0, int a1, int a2) {}
__declspec(dllexport) void __stdcall RIB_set_provider_user_data(int a0, int a1, int a2) {}
