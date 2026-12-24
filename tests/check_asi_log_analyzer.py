from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from analyze_asi_log import (  # noqa: E402
    analyze_log,
    decode_vertex_processing_mode,
    select_successful_device_creation,
)


def main() -> None:
    fixture = """\
[11:59:59.990] D3D9_ADAPTER adapter=0 vendor=0x8086 device=0x29C2 subsys=0x00000001 revision=0x00000002 driver_version=00000001:00000002 description=Intel Graphics Media Accelerator driver=Intel Graphics Media Accelerator Driver
[11:59:59.9905] D3D9_GET_ADAPTER_DISPLAY_MODE adapter=0 width=1440 height=900 refresh=60 format=22 hr=0x00000000
[11:59:59.9906] D3D9_CHECK_DEVICE_TYPE adapter=0 type=1 adapter_format=22 backbuffer_format=22 windowed=1 hr=0x00000000
[11:59:59.9907] D3D9_CHECK_DEVICE_TYPE adapter=0 type=1 adapter_format=22 backbuffer_format=75 windowed=1 hr=0x8876086A
[11:59:59.991] D3D9_GET_DEVICE_CAPS adapter=0 type=1 VS=0xFFFE0200 PS=0xFFFF0200 MaxSimTextures=2 MaxTextureStages=2 MaxRTs=1 MaxVSConst=96 VS20Temps=12 VS20DynamicFlow=0 VS20StaticFlow=1 PS20Caps=0x00000000 PS20Temps=12 PS20Slots=96 PS20DynamicFlow=0 PS20StaticFlow=0
[11:59:59.9911] D3D9_GET_DEVICE_CAPS_NATIVE adapter=0 type=1 native_vs=0xFFFE0200 native_ps=0xFFFF0200 MaxSimTextures=2 MaxTextureStages=2 MaxRTs=1 MaxVSConst=96 VS20Temps=12 VS20DynamicFlow=0 VS20StaticFlow=1 PS20Caps=0x00000000 PS20Temps=12 PS20Slots=96 PS20DynamicFlow=0 PS20StaticFlow=0
[11:59:59.9912] DEVICE_GET_DEVICE_CAPS_NATIVE hr=0x00000000 device=0000D000 caller=0x00C65EAD caller_rva=0x00005EAD native_vs=0xFFFE0200 native_ps=0xFFFF0200 native_max_vs_const=96 native_vs20_caps=0x00000000 native_vs20_temps=12 native_vs20_dynamic=0 native_vs20_static=1 native_devcaps=0x00000000 native_hw_tnl=0 native_ps20_caps=0x00000000 native_ps20_temps=12 native_ps20_slots=96
[11:59:59.9913] DEVICE_GET_DEVICE_CAPS_RETURNED hr=0x00000000 device=0000D000 caller=0x00C65EAD caller_rva=0x00005EAD returned_vs=0xFFFE0300 returned_ps=0xFFFF0300 returned_max_vs_const=96 returned_vs20_caps=0x00000000 returned_vs20_temps=12 returned_vs20_dynamic=0 returned_vs20_static=1 returned_devcaps=0x00000000 returned_hw_tnl=0 returned_ps20_caps=0x00000000 returned_ps20_temps=12 returned_ps20_slots=96
[11:59:59.992] D3D9_CHECK_DEVICE_FORMAT adapter=0 type=1 adapter_format=22 usage=0x00000001 resource_type=3 check_format=21 hr=0x00000000
[11:59:59.993] D3D9_CHECK_DEVICE_FORMAT adapter=0 type=1 adapter_format=22 usage=0x00000001 resource_type=3 check_format=75 hr=0x8876086A
[11:59:59.994] D3D9_CHECK_DEPTH_MATCH adapter=0 type=1 adapter_format=22 render_format=21 depth_format=75 hr=0x00000000
[11:59:59.995] D3D9_CREATE_DEVICE_REQUEST adapter=0 type=1 flags=0x00000024 width=800 height=600 backbuffer_format=22 windowed=1
[11:59:59.996] D3D9_CREATE_DEVICE_RESULT hr=0x00000000
[11:59:59.9965] D3D9_CREATE_DEVICE_FINAL_RESULT hr=0x00000000 initial_flags=0x00000024 actual_flags=0x00000024 vertex_processing_mode=software software_vp_retry=0 device=0000D000
[11:59:59.997] CREATE_RENDER_TARGET width=800 height=600 format=21 multisample=0 quality=0 lockable=0 hr=0x00000000
[11:59:59.998] CREATE_DEPTH_STENCIL_SURFACE width=800 height=600 format=75 multisample=0 quality=0 discard=1 hr=0x00000000
[11:59:59.999] SET_RENDER_TARGET index=0 object=00008000 width=800 height=600 format=21 type=1 usage=0x00000001 pool=0 multisample=0 quality=0 hr=0x00000000
[11:59:59.9995] SET_DEPTH_STENCIL_SURFACE object=0000A000 width=800 height=600 format=75 type=1 usage=0x00000002 pool=0 multisample=0 quality=0 hr=0x00000000
[12:00:00.000] SHADER_OBJECT_CREATED stage=VS object=00001000 profile=VS_3_0 bytes=96 hash=aaa111 hr=0x00000000
[12:00:00.0002] VERTEX_SHADER_FALLBACK_OBJECT_MAP object=00001000 source_hash=vvv111 target_hash=aaa111 target_profile=vs_2_0
[12:00:00.0005] D3D9_SHADER_CREATE_RESULT seq=1 stage=VS source_valid=1 source_hash=aaa1110000000001 source_version=0xFFFE0300 source_bytes=96 caller=0x00C61000 caller_rva=0x00001000 thread=77 hr=0x8876086C object=00000000 fallback_used=0
[12:00:00.001] SHADER_OBJECT_CREATED stage=PS object=00002000 profile=PS_2_0 bytes=128 hash=bbb222 hr=0x00000000
[12:00:00.0012] D3D9_SHADER_CREATE_RESULT seq=2 stage=PS source_valid=1 source_hash=bbb2220000000002 source_version=0xFFFF0300 source_bytes=128 caller=0x00C62000 caller_rva=0x00002000 thread=77 hr=0x00000000 object=00002000 fallback_used=1
[12:00:00.0015] SHADER_FALLBACK_OBJECT_MAP object=00002000 source_hash=ccc333 target_hash=bbb222 target_profile=ps_2_0
[12:00:00.0016] TEXTURE_OBJECT_CREATED type=2D object=00004000 width=64 height=32 levels=1 usage=0x00000000 format=21 pool=1 hr=0x00000000
[12:00:00.0017] SET_SAMPLER_STATE sampler=0 type=2 value=3 hr=0x00000000
[12:00:00.0018] SET_RENDER_STATE state=15 value=1 hr=0x00000000
[12:00:00.0019] SET_TEXTURE_STAGE_STATE stage=0 state=1 value=4 hr=0x00000000
[12:00:00.00195] VERTEX_DECL_OBJECT_CREATED object=00006000 hr=0x00000000
[12:00:00.00196] VERTEX_DECL_ELEMENT object=00006000 index=0 stream=0 offset=0 type=2 method=0 usage=0 usage_index=0
[12:00:00.00197] VERTEX_DECL_ELEMENT object=00006000 index=1 stream=0 offset=12 type=1 method=0 usage=5 usage_index=0
[12:00:00.00198] BUFFER_OBJECT_CREATED type=VB object=00005000 length=4096 usage=0x00000008 fvf=0x00000000 pool=1 hr=0x00000000
[12:00:00.00199] BUFFER_OBJECT_CREATED type=IB object=00007000 length=1024 usage=0x00000008 format=101 pool=1 hr=0x00000000
[12:00:00.002] DRAW_CALL seq=1 frame=4 kind=DrawIndexedPrimitive device=00003000 primitive=4 primitives=12 start_vertex=0 base_vertex=0 min_vertex=0 num_vertices=36 start_index=0 bound_vs=00001000 bound_ps=00002000 vertex_decl=00006000 fvf=0x00000000 index_buffer=00007000 streams=0:00005000:0:20:1 textures=0:00004000;1:00000000 render_targets=0:00008000:800:600:21:1:1:0:0:0;1:00009000:400:300:75:1:1:0:0:0 depth_target=0000A000:800:600:75:1:2:0:0:0 viewport=0:0:800:600:00000000:3F800000 sampler_hash=abcdef0123456789 sampler_count=1 render_state_hash=12345678 render_state_count=1 texture_stage_hash=87654321 texture_stage_count=1 hr=0x00000000
[12:00:00.003] DRAW_CALL seq=2 frame=4 kind=DrawIndexedPrimitive device=00003000 primitive=4 primitives=4 start_vertex=0 base_vertex=0 min_vertex=0 num_vertices=12 start_index=36 bound_vs=00001000 bound_ps=00002000 textures=0:00004000;1:00000000 sampler_hash=abcdef0123456789 hr=0x00000000
[12:00:00.004] DRAW_CALL seq=3 frame=5 kind=DrawPrimitive device=00003000 primitive=4 primitives=2 start_vertex=0 base_vertex=0 min_vertex=0 num_vertices=6 start_index=0 bound_vs=00001000 bound_ps=00009999 hr=0x80004005
[12:00:00.0045] SHADER_OBJECT_CREATED stage=PS object=00002000 profile=PS_3_0 bytes=72 hash=ddd444 hr=0x00000000
[12:00:00.0048] DRAW_CALL seq=4 frame=6 kind=DrawPrimitive device=00003000 primitive=4 primitives=1 start_vertex=0 base_vertex=0 min_vertex=0 num_vertices=3 start_index=0 bound_vs=00001000 bound_ps=00002000 hr=0x00000000
[12:00:00.0051] D3D9_SCENE_CALL_ENTER seq=1 api=BeginScene caller=0x00C61000 caller_rva=0x00001000 thread=77
[12:00:00.0052] D3D9_SCENE_CALL_RETURN seq=1 api=BeginScene hr=0x00000000
[12:00:00.0053] D3D9_SCENE_CALL_ENTER seq=2 api=Clear rect_count=0 flags=0x00000001 color=0xFF081018 z=1.000000 stencil=0 caller=0x00C62000 caller_rva=0x00002000 thread=77
[12:00:00.00535] D3D9_API_FAILURE failure_index=2 api=IDirect3DDevice9::EndScene caller=0x00C63000 caller_rva=0x00003000 thread=78 qpc_ticks=123456790 hr=0x8876086C first=0
[12:00:00.0054] D3D9_API_FAILURE failure_index=1 api=IDirect3DDevice9::Clear caller=0x00C62000 caller_rva=0x00002000 thread=77 qpc_ticks=123456789 hr=0x8876086C first=1
[12:00:00.0055] D3D9_API_FIRST_FAILURE api=IDirect3DDevice9::Clear caller=0x00C62000 caller_rva=0x00002000 thread=77 qpc_ticks=123456789 hr=0x8876086C
[12:00:00.0056] D3D9_SCENE_CALL_RETURN seq=2 api=Clear hr=0x8876086C
[12:00:00.0057] D3D9_RESOURCE_TRANSFER seq=1 api=GetRenderTargetData src=00008000 dst=00009000 hr=0x8876086C
[12:00:00.0058] D3D9_DEVICE_QUERY seq=2 api=TestCooperativeLevel hr=0x88760868
[12:00:00.00585] D3D9_STATE_READBACK seq=1 api=GetFVF fvf=0x00000002 caller=0x00C64000 caller_rva=0x00004000 thread=77 hr=0x00000000
[12:00:00.00587] D3D9_STATE_READBACK seq=2 api=GetPixelShaderConstantF start=4 count=2 output=0x00123400 caller=0x00C65000 caller_rva=0x00005000 thread=78 hr=0x8876086C
[12:00:00.0059] DEVICE_PRESENT_FAILED hr=0x88760868
[12:00:00.006] DEVICE_RESET_RESULT hr=0x88760868
"""
    with tempfile.TemporaryDirectory() as temporary:
        log_path = Path(temporary) / "IVLegacy.log"
        log_path.write_text(fixture, encoding="utf-8")
        report = analyze_log(log_path)

    assert report["shader_objects_observed"] == 2
    assert report["shader_create_event_count"] == 2
    assert report["shader_create_failure_count"] == 1
    assert report["shader_create_events"][0]["stage"] == "VS"
    assert report["shader_create_events"][0]["source_hash"] == "AAA1110000000001"
    assert report["shader_create_events"][0]["succeeded"] is False
    assert report["shader_create_events"][0]["caller_rva"] == 0x1000
    assert report["shader_create_events"][0]["object"] is None
    assert report["shader_create_events"][1]["stage"] == "PS"
    assert report["shader_create_events"][1]["fallback_used"] is True
    assert report["draw_calls_observed"] == 4
    assert report["successful_draw_calls"] == 3
    assert report["failed_draw_calls"] == 1
    assert report["present_failures"] == 1
    assert report["reset_failures"] == 1
    assert report["d3d9_api_failure_count"] == 2
    assert [item["failure_index"] for item in report["d3d9_api_failures"]] == [1, 2]
    first_failure = report["d3d9_api_first_failure"]
    assert first_failure["api"] == "IDirect3DDevice9::Clear"
    assert first_failure["failure_index"] == 1
    assert first_failure["caller_va"] == 0x00C62000
    assert first_failure["caller_rva"] == 0x00002000
    assert first_failure["hr"] == "0x8876086C"
    assert first_failure["qpc_ticks"] == 123456789
    assert first_failure["first_marker_log_line"] is not None
    assert report["d3d9_api_failures"][0]["qpc_ticks"] == 123456789
    assert report["d3d9_api_failures"][0]["first"] is True
    assert len(report["d3d9_scene_call_events"]) == 4
    assert report["d3d9_scene_call_events"][2]["api"] == "Clear"
    assert report["d3d9_scene_call_events"][2]["event"] == "enter"
    assert report["d3d9_scene_call_events"][3]["hr"] == "0x8876086C"
    assert report["d3d9_resource_transfer_events"][0]["api"] == "GetRenderTargetData"
    assert report["d3d9_resource_transfer_events"][0]["succeeded"] is False
    assert report["d3d9_device_query_events"][0]["api"] == "TestCooperativeLevel"
    assert report["d3d9_device_query_events"][0]["succeeded"] is False
    readbacks = report["d3d9_state_readback_events"]
    assert len(readbacks) == 2
    assert readbacks[0]["api"] == "GetFVF"
    assert readbacks[0]["arguments"]["fvf"] == "0x00000002"
    assert readbacks[0]["caller_va"] == 0x00C64000
    assert readbacks[0]["caller_rva"] == 0x00004000
    assert readbacks[0]["thread"] == 77
    assert readbacks[0]["succeeded"] is True
    assert readbacks[1]["api"] == "GetPixelShaderConstantF"
    assert readbacks[1]["arguments"]["start"] == "4"
    assert readbacks[1]["arguments"]["count"] == "2"
    assert readbacks[1]["caller_rva"] == 0x00005000
    assert readbacks[1]["thread"] == 78
    assert readbacks[1]["succeeded"] is False
    assert readbacks[1]["hr"] == "0x8876086C"
    assert report["frames_observed"] == 3
    assert report["unresolved_shader_references"] == 1

    assert len(report["adapter_identifiers"]) == 1
    adapter = report["adapter_identifiers"][0]
    assert adapter["vendor_id"] == 0x8086
    assert adapter["device_id"] == 0x29C2
    assert adapter["driver_version_high"] == 1
    assert adapter["driver_version_low"] == 2
    assert adapter["description"] == "Intel Graphics Media Accelerator"
    assert adapter["driver"] == "Intel Graphics Media Accelerator Driver"
    assert report["adapter_display_modes"] == [{
        "adapter": 0,
        "width": 1440,
        "height": 900,
        "refresh_rate": 60,
        "format": 22,
        "hr": "0x00000000",
        "succeeded": True,
        "log_line": 2,
    }]
    assert len(report["device_type_checks"]) == 2
    assert report["device_type_checks"][0]["supported"] is True
    assert report["device_type_checks"][1]["supported"] is False
    assert report["device_type_checks"][1]["backbuffer_format"] == 75
    assert report["device_capability_snapshots"][0]["vertex_shader"]["profile"] == "vs_2_0"
    assert report["device_capability_snapshots"][0]["pixel_shader"]["profile"] == "ps_2_0"
    assert report["device_capability_snapshots"][0]["max_simultaneous_render_targets"] == 1
    native_d3d9_caps = report["device_capability_snapshots"][1]
    assert native_d3d9_caps["source"] == "d3d9_adapter_query"
    assert native_d3d9_caps["stage"] == "native"
    assert native_d3d9_caps["pixel_shader"]["profile"] == "ps_2_0"
    native_device_caps = report["device_capability_snapshots"][2]
    assert native_device_caps["stage"] == "native"
    assert native_device_caps["caller_va"] == 0x00C65EAD
    assert native_device_caps["caller_rva"] == 0x00005EAD
    assert native_device_caps["pixel_shader"]["profile"] == "ps_2_0"
    assert native_device_caps["device"] == "d000"
    assert native_device_caps["max_vertex_shader_constants"] == 96
    assert native_device_caps["vs20_caps"] == 0
    assert native_device_caps["vs20_temps"] == 12
    assert native_device_caps["vs20_dynamic_flow_depth"] == 0
    assert native_device_caps["vs20_static_flow_depth"] == 1
    returned_device_caps = report["device_capability_snapshots"][3]
    assert returned_device_caps["stage"] == "caller_visible"
    assert returned_device_caps["pixel_shader"]["profile"] == "ps_3_0"
    assert returned_device_caps["device"] == "d000"
    assert returned_device_caps["max_vertex_shader_constants"] == 96
    assert returned_device_caps["vs20_temps"] == 12
    assert returned_device_caps["vs20_static_flow_depth"] == 1
    assert returned_device_caps["caller_rva"] == 0x00005EAD
    assert report["device_format_checks"]["count"] == 2
    assert report["device_format_checks"]["supported_count"] == 1
    assert report["device_format_checks"]["unsupported_count"] == 1
    assert report["device_format_checks"]["checks"][1]["check_format"] == 75
    assert report["depth_stencil_format_checks"]["supported_count"] == 1
    assert report["device_create_events"][0]["event"] == "request"
    assert report["device_create_events"][0]["vertex_processing_mode"] == "software"
    assert report["device_create_events"][0]["requests_software_vertex_processing"] is True
    assert report["device_create_events"][0]["requests_hardware_vertex_processing"] is False
    assert report["device_create_events"][1]["succeeded"] is True
    assert report["successful_device_creation"]["vertex_processing_mode"] == "software"
    assert report["successful_device_creation"]["behavior_flags"] == 0x24
    assert report["successful_device_creation"]["pure_device"] is False
    assert report["successful_device_creation"]["multithreaded"] is True
    assert report["successful_device_creation"]["device"] == "d000"
    assert report["successful_device_creation"]["software_vp_retry"] is False
    assert report["successful_device_creation"]["initial_behavior_flags"] == 0x24
    retry_selection = select_successful_device_creation([
        {
            "event": "request", "behavior_flags": 0x44,
            "vertex_processing_mode": "hardware",
            "requests_hardware_vertex_processing": True,
            "requests_software_vertex_processing": False,
            "requests_mixed_vertex_processing": False,
            "pure_device": False, "multithreaded": True, "log_line": 20,
        },
        {"event": "result", "hr": "0x8876086A", "succeeded": False, "log_line": 21},
        {
            "event": "retry", "original_flags": 0x44, "retry_flags": 0x24,
            "native_hw_tnl": 0, "caps_hr": "0x00000000", "log_line": 22,
        },
        {"event": "retry_result", "hr": "0x00000000", "succeeded": True, "log_line": 23},
    ])
    assert retry_selection["software_vp_retry"] is True
    assert retry_selection["original_behavior_flags"] == 0x44
    assert retry_selection["behavior_flags"] == 0x24
    assert retry_selection["vertex_processing_mode"] == "software"
    assert retry_selection["create_hr"] == "0x00000000"
    assert decode_vertex_processing_mode(0x14) == "unspecified"
    assert report["render_target_create_requests"][0]["format"] == 21
    assert report["depth_stencil_create_requests"][0]["format"] == 75
    assert report["render_target_bind_events"][0]["object"] == "8000"
    assert report["depth_stencil_bind_events"][0]["object"] == "a000"

    assert report["draw_calls"][0]["device"] == "3000"
    top = report["shader_pair_usage"][0]
    assert top["draw_calls"] == 2
    assert top["primitive_submissions"] == 16
    assert top["vertex_shader_hash"] == "aaa111"
    assert top["pixel_shader_hash"] == "bbb222"
    assert top["frames"] == [4]
    assert report["draw_calls"][0]["vertex_shader_source_hash"] == "vvv111"
    assert report["draw_calls"][0]["vertex_shader_fallback"]["target_profile"] == "vs_2_0"
    vertex_fallback = report["vertex_shader_fallback_usage"][0]
    assert vertex_fallback["source_shader_hash"] == "vvv111"
    assert vertex_fallback["replacement_shader_hash"] == "aaa111"
    assert vertex_fallback["draw_calls"] == 4
    assert vertex_fallback["successful_draw_calls"] == 3
    assert vertex_fallback["failed_draw_calls"] == 1
    assert vertex_fallback["primitive_submissions"] == 19
    assert vertex_fallback["successful_primitive_submissions"] == 17
    fallback = report["shader_fallback_usage"][0]
    assert fallback["source_shader_hash"] == "ccc333"
    assert fallback["replacement_shader_hash"] == "bbb222"
    assert fallback["draw_calls"] == 2
    assert fallback["successful_draw_calls"] == 2
    assert fallback["failed_draw_calls"] == 0
    assert fallback["primitive_submissions"] == 16
    assert fallback["successful_primitive_submissions"] == 16
    assert report["texture_objects_observed"] == 1
    texture = report["texture_object_usage"][0]
    assert texture["object"] == "4000"
    assert texture["descriptor"]["width"] == 64
    assert texture["descriptor"]["height"] == 32
    assert texture["draw_calls"] == 2
    assert report["draw_calls"][0]["sampler_state_hash"] == "abcdef0123456789"
    assert report["draw_calls"][0]["sampler_state_count"] == 1
    assert report["draw_calls"][0]["render_state_hash"] == "12345678"
    assert report["draw_calls"][0]["render_state_count"] == 1
    assert report["draw_calls"][0]["texture_stage_state_hash"] == "87654321"
    assert report["draw_calls"][0]["texture_stage_state_count"] == 1
    assert report["draw_calls"][0]["texture_bindings"][0]["descriptor"]["format"] == 21
    draw_targets = report["draw_calls"][0]["render_targets"]
    assert len(draw_targets) == 2
    assert draw_targets[0]["index"] == 0
    assert draw_targets[0]["object"] == "8000"
    assert draw_targets[0]["width"] == 800
    assert draw_targets[0]["format"] == 21
    assert draw_targets[1]["index"] == 1
    assert draw_targets[1]["object"] == "9000"
    assert draw_targets[1]["width"] == 400
    assert draw_targets[1]["height"] == 300
    assert draw_targets[1]["format"] == 75
    depth_target = report["draw_calls"][0]["depth_stencil_target"]
    assert depth_target["object"] == "a000"
    assert depth_target["width"] == 800
    assert depth_target["format"] == 75
    viewport = report["draw_calls"][0]["viewport"]
    assert viewport == {
        "x": 0,
        "y": 0,
        "width": 800,
        "height": 600,
        "min_z_bits": 0,
        "max_z_bits": 0x3F800000,
    }
    assert report["draw_calls"][1]["viewport"] is None
    assert report["render_target_objects_observed"] == 2
    assert report["depth_stencil_objects_observed"] == 1
    assert len(report["render_target_usage"]) == 2
    assert report["render_target_usage"][0]["draw_calls"] == 1
    assert report["render_target_usage"][0]["shader_pairs"]
    assert report["depth_stencil_target_usage"][0]["draw_calls"] == 1
    assert report["draw_calls"][1]["render_targets"] == []
    assert report["draw_calls"][1]["depth_stencil_target"] is None
    assert report["vertex_declarations_observed"] == 1
    vertex_decl = report["draw_calls"][0]["vertex_declaration"]
    assert vertex_decl["object"] == "6000"
    assert vertex_decl["elements"][0]["usage"] == 0
    assert vertex_decl["elements"][1]["offset"] == 12
    assert report["draw_calls"][0]["index_buffer_object"] == "7000"
    assert report["buffer_objects_observed"] == 2
    assert report["draw_calls"][0]["index_buffer"]["length_bytes"] == 1024
    assert report["draw_calls"][0]["index_buffer"]["format"] == 101
    assert report["draw_calls"][0]["stream_bindings"][0]["buffer_descriptor"]["length_bytes"] == 4096
    assert report["draw_calls"][0]["stream_bindings"][0]["buffer_descriptor"]["type"] == "VB"
    stream_binding = report["draw_calls"][0]["stream_bindings"][0]
    assert stream_binding["stream"] == 0
    assert stream_binding["buffer"] == "5000"
    assert stream_binding["offset"] == 0
    assert stream_binding["stride"] == 20
    assert stream_binding["frequency"] == 1
    assert stream_binding["buffer_descriptor"]["type"] == "VB"
    assert stream_binding["buffer_descriptor"]["length_bytes"] == 4096
    assert report["draw_calls"][3]["pixel_shader_fallback"] is None
    assert report["draw_calls"][3]["pixel_shader_key"] == "PS:ddd444"

    vs = next(x for x in report["shader_usage"] if x["shader_key"] == "VS:aaa111")
    assert vs["draw_calls"] == 4

    print("PASS: IVLegacy log parser correlates shader objects, hashes and D3D9 draws")


if __name__ == "__main__":
    main()
