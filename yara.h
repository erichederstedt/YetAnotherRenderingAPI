#ifndef YARA
#define YARA

enum PRIMITIVE_TOPOLOGY
{
    PRIMITIVE_TOPOLOGY_POINTLIST,
    PRIMITIVE_TOPOLOGY_LINELIST,
    PRIMITIVE_TOPOLOGY_LINESTRIP,
    PRIMITIVE_TOPOLOGY_TRIANGLELIST,
    PRIMITIVE_TOPOLOGY_TRIANGLESTRIP,
    PRIMITIVE_TOPOLOGY_LINELIST_ADJ,
    PRIMITIVE_TOPOLOGY_LINESTRIP_ADJ,
    PRIMITIVE_TOPOLOGY_TRIANGLELIST_ADJ,
    PRIMITIVE_TOPOLOGY_TRIANGLESTRIP_ADJ,
    _PRIMITIVE_TOPOLOGY_COUNT
};
enum DESCRIPTOR_TYPE
{
    DESCRIPTOR_TYPE_CBV_SRV_UAV,
    DESCRIPTOR_TYPE_SAMPLER,
    DESCRIPTOR_TYPE_RTV,
    DESCRIPTOR_TYPE_DSV,
    _DESCRIPTOR_TYPE_COUNT
};
enum BIND_TYPE
{
    BIND_TYPE_SRV,
    BIND_TYPE_UAV,
    BIND_TYPE_CBV,
    BIND_TYPE_DSV,
    BIND_TYPE_RTV,
    _BIND_TYPE_COUNT
};
enum BUFFER_TYPE
{
    BUFFER_TYPE_BUFFER,
    BUFFER_TYPE_TEXTRUE2D,
    _BUFFER_TYPE_COUNT
};
enum BUFFER_USAGE
{
    BUFFER_USAGE_STATIC,
    BUFFER_USAGE_DYNAMIC,
    _BUFFER_USAGE_COUNT
};
enum RESOURCE_STATE
{
    RESOURCE_STATE_UNKNOWN,
    // READ
    RESOURCE_STATE_VERTEX_BUFFER,
    RESOURCE_STATE_INDEX_BUFFER,
    RESOURCE_STATE_CONSTANT_BUFFER,
    RESOURCE_STATE_STRUCTURED_BUFFER,
    // WRITE
    RESOURCE_STATE_RENDER_TARGET,
    RESOURCE_STATE_UNORDERED_ACCESS,
    RESOURCE_STATE_DEPTH,
    RESOURCE_STATE_COPY_DEST,
    // SPECIAL
    RESOURCE_STATE_PRESENT,
    _RESOURCE_STATE_COUNT
};
enum FORMAT
{
    FORMAT_UNKNOWN,
    FORMAT_R32G32B32A32_TYPELESS,
    FORMAT_R32G32B32A32_FLOAT,
    FORMAT_R32G32B32A32_UINT,
    FORMAT_R32G32B32A32_SINT,
    FORMAT_R32G32B32_TYPELESS,
    FORMAT_R32G32B32_FLOAT,
    FORMAT_R32G32B32_UINT,
    FORMAT_R32G32B32_SINT,
    FORMAT_R32G32_TYPELESS,
    FORMAT_R32G32_FLOAT,
    FORMAT_R32G32_UINT,
    FORMAT_R32G32_SINT,
    FORMAT_R32_TYPELESS,
    FORMAT_D32_FLOAT,
    FORMAT_R32_FLOAT,
    FORMAT_R32_UINT,
    FORMAT_R32_SINT,

    FORMAT_R16G16B16A16_TYPELESS,
    FORMAT_R16G16B16A16_FLOAT,
    FORMAT_R16G16B16A16_UNORM,
    FORMAT_R16G16B16A16_UINT,
    FORMAT_R16G16B16A16_SNORM,
    FORMAT_R16G16B16A16_SINT,
    FORMAT_R16G16_TYPELESS,
    FORMAT_R16G16_FLOAT,
    FORMAT_R16G16_UNORM,
    FORMAT_R16G16_UINT,
    FORMAT_R16G16_SNORM,
    FORMAT_R16G16_SINT,
    FORMAT_R16_TYPELESS,
    FORMAT_R16_FLOAT,
    FORMAT_D16_UNORM,
    FORMAT_R16_UNORM,
    FORMAT_R16_UINT,
    FORMAT_R16_SNORM,
    FORMAT_R16_SINT,

    FORMAT_R8G8B8A8_TYPELESS,
    FORMAT_R8G8B8A8_UNORM,
    FORMAT_R8G8B8A8_UNORM_SRGB,
    FORMAT_R8G8B8A8_UINT,
    FORMAT_R8G8B8A8_SNORM,
    FORMAT_R8G8B8A8_SINT,
    FORMAT_R8G8_TYPELESS,
    FORMAT_R8G8_UNORM,
    FORMAT_R8G8_UINT,
    FORMAT_R8G8_SNORM,
    FORMAT_R8G8_SINT,
    FORMAT_R8_TYPELESS,
    FORMAT_R8_UNORM,
    FORMAT_R8_UINT,
    FORMAT_R8_SNORM,
    FORMAT_R8_SINT,

    FORMAT_R10G10B10A2_TYPELESS,
    FORMAT_R10G10B10A2_UNORM,
    FORMAT_R10G10B10A2_UINT,
    FORMAT_R11G11B10_FLOAT,
    FORMAT_R24G8_TYPELESS,
    FORMAT_D24_UNORM_S8_UINT,
    FORMAT_A8_UNORM,
    FORMAT_R1_UNORM,
    FORMAT_R9G9B9E5_SHAREDEXP,
    FORMAT_R8G8_B8G8_UNORM,
    FORMAT_G8R8_G8B8_UNORM,
    FORMAT_B5G6R5_UNORM,
    FORMAT_B5G5R5A1_UNORM,
    FORMAT_B8G8R8A8_UNORM,
    FORMAT_B8G8R8X8_UNORM,
    FORMAT_B8G8R8A8_TYPELESS,
    FORMAT_B8G8R8A8_UNORM_SRGB,
    FORMAT_B8G8R8X8_TYPELESS,
    FORMAT_B8G8R8X8_UNORM_SRGB,
    FORMAT_B4G4R4A4_UNORM,

    FORMAT_BC1_TYPELESS,
    FORMAT_BC1_UNORM,
    FORMAT_BC1_UNORM_SRGB,
    FORMAT_BC2_TYPELESS,
    FORMAT_BC2_UNORM,
    FORMAT_BC2_UNORM_SRGB,
    FORMAT_BC3_TYPELESS,
    FORMAT_BC3_UNORM,
    FORMAT_BC3_UNORM_SRGB,
    FORMAT_BC4_TYPELESS,
    FORMAT_BC4_UNORM,
    FORMAT_BC4_SNORM,
    FORMAT_BC5_TYPELESS,
    FORMAT_BC5_UNORM,
    FORMAT_BC5_SNORM,
    FORMAT_BC6H_TYPELESS,
    FORMAT_BC6H_UF16,
    FORMAT_BC6H_SF16,
    FORMAT_BC7_TYPELESS,
    FORMAT_BC7_UNORM,
    FORMAT_BC7_UNORM_SRGB,

    _FORMAT_COUNT
};
static int format_is_block_compressed(enum FORMAT format)
{
    return (format >= FORMAT_BC1_TYPELESS && format <= FORMAT_BC7_UNORM_SRGB);
}
static size_t format_bit_size(enum FORMAT format)
{
    switch (format)
    {
    case FORMAT_R32G32B32A32_TYPELESS:
    case FORMAT_R32G32B32A32_FLOAT:
    case FORMAT_R32G32B32A32_SINT:
    case FORMAT_R32G32B32A32_UINT:
        return 128;

    case FORMAT_R32G32B32_TYPELESS:
    case FORMAT_R32G32B32_FLOAT:
    case FORMAT_R32G32B32_UINT:
    case FORMAT_R32G32B32_SINT:
        return 96;

    case FORMAT_R32G32_TYPELESS:
    case FORMAT_R32G32_FLOAT:
    case FORMAT_R32G32_UINT:
    case FORMAT_R32G32_SINT:
    case FORMAT_R16G16B16A16_TYPELESS:
    case FORMAT_R16G16B16A16_FLOAT:
    case FORMAT_R16G16B16A16_UNORM:
    case FORMAT_R16G16B16A16_UINT:
    case FORMAT_R16G16B16A16_SNORM:
    case FORMAT_R16G16B16A16_SINT:
        return 64;

    case FORMAT_R32_TYPELESS:
    case FORMAT_D32_FLOAT:
    case FORMAT_R32_FLOAT:
    case FORMAT_R32_UINT:
    case FORMAT_R32_SINT:
    case FORMAT_R16G16_TYPELESS:
    case FORMAT_R16G16_FLOAT:
    case FORMAT_R16G16_UNORM:
    case FORMAT_R16G16_UINT:
    case FORMAT_R16G16_SNORM:
    case FORMAT_R16G16_SINT:
    case FORMAT_R8G8B8A8_TYPELESS:
    case FORMAT_R8G8B8A8_UNORM:
    case FORMAT_R8G8B8A8_UNORM_SRGB:
    case FORMAT_R8G8B8A8_UINT:
    case FORMAT_R8G8B8A8_SNORM:
    case FORMAT_R8G8B8A8_SINT:
    case FORMAT_R10G10B10A2_TYPELESS:
    case FORMAT_R10G10B10A2_UNORM:
    case FORMAT_R10G10B10A2_UINT:
    case FORMAT_R11G11B10_FLOAT:
    case FORMAT_R24G8_TYPELESS:
    case FORMAT_D24_UNORM_S8_UINT:
    case FORMAT_R9G9B9E5_SHAREDEXP:
    case FORMAT_R8G8_B8G8_UNORM:
    case FORMAT_G8R8_G8B8_UNORM:
    case FORMAT_B8G8R8A8_UNORM:
    case FORMAT_B8G8R8X8_UNORM:
    case FORMAT_B8G8R8A8_TYPELESS:
    case FORMAT_B8G8R8A8_UNORM_SRGB:
    case FORMAT_B8G8R8X8_TYPELESS:
    case FORMAT_B8G8R8X8_UNORM_SRGB:
        return 32;

    case FORMAT_R16_TYPELESS:
    case FORMAT_R16_FLOAT:
    case FORMAT_D16_UNORM:
    case FORMAT_R16_UNORM:
    case FORMAT_R16_UINT:
    case FORMAT_R16_SNORM:
    case FORMAT_R16_SINT:
    case FORMAT_R8G8_TYPELESS:
    case FORMAT_R8G8_UNORM:
    case FORMAT_R8G8_UINT:
    case FORMAT_R8G8_SNORM:
    case FORMAT_R8G8_SINT:
    case FORMAT_B5G6R5_UNORM:
    case FORMAT_B5G5R5A1_UNORM:
    case FORMAT_B4G4R4A4_UNORM:
        return 16;

    case FORMAT_R8_TYPELESS:
    case FORMAT_R8_UNORM:
    case FORMAT_R8_UINT:
    case FORMAT_R8_SNORM:
    case FORMAT_R8_SINT:
    case FORMAT_A8_UNORM:
        return 8;

    // Block-compressed formats:
    case FORMAT_BC1_TYPELESS:
    case FORMAT_BC1_UNORM:
    case FORMAT_BC1_UNORM_SRGB:
    case FORMAT_BC4_TYPELESS:
    case FORMAT_BC4_UNORM:
    case FORMAT_BC4_SNORM:
        return 4; // Averaged out of a 8 byte 4x4 pixel block

    case FORMAT_BC2_TYPELESS:
    case FORMAT_BC2_UNORM:
    case FORMAT_BC2_UNORM_SRGB:
    case FORMAT_BC3_TYPELESS:
    case FORMAT_BC3_UNORM:
    case FORMAT_BC3_UNORM_SRGB:
    case FORMAT_BC5_TYPELESS:
    case FORMAT_BC5_UNORM:
    case FORMAT_BC5_SNORM:
    case FORMAT_BC6H_TYPELESS:
    case FORMAT_BC6H_UF16:
    case FORMAT_BC6H_SF16:
    case FORMAT_BC7_TYPELESS:
    case FORMAT_BC7_UNORM:
    case FORMAT_BC7_UNORM_SRGB:
        return 8; // Averaged out of a 16 byte 4x4 pixel block

    case FORMAT_R1_UNORM:
        return 1;
    }

    return 0; // Unsupported format
}
#ifndef MAX
#define YARA_MAX
#define MAX(a,b) (((a)>(b))?(a):(b))
#endif
static inline size_t format_compute_mip_size(enum FORMAT format, int width, int height)
{
    if (format_is_block_compressed(format))
    {
        return MAX(1, ( (width + 3) / 4 ) ) * MAX(1, ( (height + 3) / 4 ) ) * ((format_bit_size(format) == 4) ? 8 : 16);
    }
    else
    {
        size_t bits_per_pixel = format_bit_size(format);
        if (bits_per_pixel == 0) return 0;
        size_t row_bytes = (width * bits_per_pixel + 7) / 8;
        return row_bytes * height;
    }
}
static inline size_t format_compute_row_pitch_size(enum FORMAT format, int width)
{
    if (format == FORMAT_UNKNOWN)
    {
        return width;
    }
    else if (format_is_block_compressed(format))
    {
        return MAX( 1, ((width+3)/4) ) * ((format_bit_size(format) == 4) ? 8 : 16);
    }
    else
    {
        size_t bits_per_pixel = format_bit_size(format);
        if (bits_per_pixel == 0) return 0;
        size_t row_bytes = (width * bits_per_pixel + 7) / 8;
        return row_bytes;
    }
}
#ifdef YARA_MAX
#undef MAX
#undef YARA_MAX
#endif
enum INPUT_ELEMENT_CLASSIFICATION
{
    INPUT_ELEMENT_CLASSIFICATION_PER_VERTEX,
    INPUT_ELEMENT_CLASSIFICATION_PER_INSTANCE,

    _INPUT_ELEMENT_CLASSIFICATION_COUNT
};
enum BLEND_TYPE
{
    BLEND_TYPE_ZERO,
    BLEND_TYPE_ONE,
    BLEND_TYPE_SRC_COLOR,
    BLEND_TYPE_INV_SRC_COLOR,
    BLEND_TYPE_SRC_ALPHA,
    BLEND_TYPE_INV_SRC_ALPHA,
    BLEND_TYPE_DEST_ALPHA,
    BLEND_TYPE_INV_DEST_ALPHA,
    BLEND_TYPE_DEST_COLOR,
    BLEND_TYPE_INV_DEST_COLOR,
    BLEND_TYPE_SRC_ALPHA_SAT,
    BLEND_TYPE_BLEND_FACTOR,
    BLEND_TYPE_INV_BLEND_FACTOR,
    BLEND_TYPE_SRC1_COLOR,
    BLEND_TYPE_INV_SRC1_COLOR,
    BLEND_TYPE_SRC1_ALPHA,
    BLEND_TYPE_INV_SRC1_ALPHA,
    BLEND_TYPE_ALPHA_FACTOR,
    BLEND_TYPE_INV_ALPHA_FACTOR,

    _BLEND_TYPE_COUNT
};
enum BLEND_OP
{
    BLEND_OP_ADD,
    BLEND_OP_SUBTRACT,
    BLEND_OP_REV_SUBTRACT,
    BLEND_OP_MIN,
    BLEND_OP_MAX,

    _BLEND_OP_COUNT
};
enum LOGIC_OP
{
    LOGIC_OP_CLEAR,
    LOGIC_OP_SET,
    LOGIC_OP_COPY,
    LOGIC_OP_COPY_INVERTED,
    LOGIC_OP_NOOP,
    LOGIC_OP_INVERT,
    LOGIC_OP_AND,
    LOGIC_OP_NAND,
    LOGIC_OP_OR,
    LOGIC_OP_NOR,
    LOGIC_OP_XOR,
    LOGIC_OP_EQUIV,
    LOGIC_OP_AND_REVERSE,
    LOGIC_OP_AND_INVERTED,
    LOGIC_OP_OR_REVERSE,
    LOGIC_OP_OR_INVERTED,

    _LOGIC_OP_COUNT
};
enum FILL_MODE
{
    FILL_MODE_WIREFRAME,
    FILL_MODE_SOLID,

    _FILL_MODE_COUNT
};
enum CULL_MODE
{
    CULL_MODE_NONE,
    CULL_MODE_FRONT,
    CULL_MODE_BACK,

    _CULL_MODE_COUNT
};
enum CONSERVATIVE_RASTERIZATION_MODE
{
    CONSERVATIVE_RASTERIZATION_MODE_OFF,
    CONSERVATIVE_RASTERIZATION_MODE_ON,

    _CONSERVATIVE_RASTERIZATION_MODE_COUNT
};
enum STENCIL_OP
{
    STENCIL_OP_KEEP,
    STENCIL_OP_ZERO,
    STENCIL_OP_REPLACE,
    STENCIL_OP_INCR_SAT,
    STENCIL_OP_DECR_SAT,
    STENCIL_OP_INVERT,
    STENCIL_OP_INCR,
    STENCIL_OP_DECR,

    _STENCIL_OP_COUNT
};
enum COMPARISON_FUNC
{
    COMPARISON_FUNC_NEVER,
    COMPARISON_FUNC_LESS,
    COMPARISON_FUNC_EQUAL,
    COMPARISON_FUNC_LESS_EQUAL,
    COMPARISON_FUNC_GREATER,
    COMPARISON_FUNC_NOT_EQUAL,
    COMPARISON_FUNC_GREATER_EQUAL,
    COMPARISON_FUNC_ALWAYS,

    _COMPARISON_FUNC_COUNT
};
enum DEPTH_WRITE_MASK
{
    DEPTH_WRITE_MASK_ZERO,
    DEPTH_WRITE_MASK_ALL,

    _DEPTH_WRITE_MASK_COUNT
};
enum PRIMITIVE_TOPOLOGY_TYPE
{
    PRIMITIVE_TOPOLOGY_TYPE_UNDEFINED,
    PRIMITIVE_TOPOLOGY_TYPE_POINT,
    PRIMITIVE_TOPOLOGY_TYPE_LINE,
    PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
    PRIMITIVE_TOPOLOGY_TYPE_PATCH,

    _PRIMITIVE_TOPOLOGY_TYPE_COUNT
};
enum COLOR_WRITE_ENABLE
{
    COLOR_WRITE_ENABLE_RED	= 1,
    COLOR_WRITE_ENABLE_GREEN	= 2,
    COLOR_WRITE_ENABLE_BLUE	= 4,
    COLOR_WRITE_ENABLE_ALPHA	= 8,
    COLOR_WRITE_ENABLE_ALL	= ( ( ( COLOR_WRITE_ENABLE_RED | COLOR_WRITE_ENABLE_GREEN )  | COLOR_WRITE_ENABLE_BLUE )  | COLOR_WRITE_ENABLE_ALPHA ) 
};

struct Device;
struct Command_Queue;
struct Swapchain;
struct Command_List;
struct Descriptor_Set;
struct Buffer;
struct Upload_Buffer;
struct Shader_Resource_View;
struct Constant_Buffer_View;
struct Depth_Stencil_View;
struct Render_Target_View;
struct Shader;
struct Pipeline_State_Object;
struct Fence;

struct Swapchain_Descriptor
{
    void* window;
    unsigned int backbuffer_count;
    enum FORMAT format;
    unsigned long long width;
    unsigned long long height;
};
struct Buffer_Descriptor
{
    enum BUFFER_USAGE buffer_usage;
    unsigned long long width;
    unsigned long long height;
    enum BUFFER_TYPE buffer_type;
    enum BIND_TYPE bind_types[_BIND_TYPE_COUNT];
    size_t bind_types_count;
    enum FORMAT format;
    unsigned int mip_count;
    unsigned int array_count;
};
struct Input_Element_Descriptor
{
    union
    {
        char* name; // D3D12
        unsigned int slot; // VULKAN
    } element_binding; 
    unsigned int element_index;
    enum FORMAT format;
    unsigned int buffer_index;
    unsigned int offset;
    enum INPUT_ELEMENT_CLASSIFICATION element_classification;
    unsigned int instance_rate;
};
struct Render_Target_Blend_Descriptor
{
    int blend_enable;
    int logic_op_enable;
    enum BLEND_TYPE src_blend_type;
    enum BLEND_TYPE dest_blend_type;
    enum BLEND_OP blend_op;
    enum BLEND_TYPE src_blend_type_alpha;
    enum BLEND_TYPE dest_blend_type_alpha;
    enum BLEND_OP blend_op_alpha;
    enum LOGIC_OP logic_op;
    unsigned char render_target_write_mask;
};
struct Blend_Descriptor
{
    int alpha_to_coverage_enable;
    int independent_blend_enable;
    struct Render_Target_Blend_Descriptor render_target_blend_descriptors[8];
};
struct Rasterizer_Descriptor
{
    enum FILL_MODE fill_mode;
    enum CULL_MODE cull_mode;
    int front_counter_clockwise;
    int depth_bias;
    float depth_bias_clamp;
    float slope_scaled_depth_bias;
    int depth_clip_enable;
    int multisample_enable;
    int antialiased_line_enable;
    unsigned int forced_sample_count;
    enum CONSERVATIVE_RASTERIZATION_MODE conservative_raster;
};
struct Depth_Stencil_Op_Descriptor
{
    enum STENCIL_OP stencil_fail_op;
    enum STENCIL_OP stencil_depth_fail_op;
    enum STENCIL_OP stencil_pass_op;
    enum COMPARISON_FUNC stencil_func;
};
struct Depth_Stencil_Descriptor
{
    int depth_enable;
    enum DEPTH_WRITE_MASK depth_write_mask;
    enum COMPARISON_FUNC depth_func;
    int stencil_enable;
    unsigned char stencil_read_mask;
    unsigned char stencil_write_mask;
    struct Depth_Stencil_Op_Descriptor front_face_op;
    struct Depth_Stencil_Op_Descriptor back_face_op;
};
struct Sample_Descriptor
{
    unsigned int count;
    unsigned int quality;
};
struct Pipeline_State_Object_Descriptor
{
    struct Shader* shader;
    struct Input_Element_Descriptor* input_element_descriptors;
    unsigned int input_element_descriptors_count;
    struct Blend_Descriptor blend_descriptor;
    unsigned int sample_mask;
    struct Rasterizer_Descriptor rasterizer_descriptor;
    struct Depth_Stencil_Descriptor depth_stencil_descriptor;
    enum PRIMITIVE_TOPOLOGY_TYPE primitive_topology_type;
    unsigned int render_target_count;
    enum FORMAT render_target_formats[8];
    enum FORMAT depth_stencil_format;
    struct Sample_Descriptor sample_descriptor;
};
struct Viewport
{
    float x;
    float y;
    float width;
    float height;
    float min_depth;
    float max_depth;
};
struct Rect
{
    long left;
    long top;
    long right;
    long bottom;
};

int device_create(struct Device** out_device);
void device_destroy(struct Device* device);
int device_create_command_queue(struct Device* device, struct Command_Queue** out_command_queue);
int device_create_swapchain(struct Device* device, struct Command_Queue* command_queue, struct Swapchain_Descriptor swapchain_descriptor, struct Swapchain** out_swapchain);
int device_create_command_list(struct Device* device, struct Command_List** out_command_list);
int device_create_descriptor_set(struct Device* device, enum DESCRIPTOR_TYPE descriptor_type, size_t descriptor_count, struct Descriptor_Set** out_descriptor_set);
int device_create_buffer(struct Device* device, struct Buffer_Descriptor buffer_description, struct Buffer** out_buffer);
int device_create_upload_buffer(struct Device* device, void* opt_data, unsigned long long data_size, struct Upload_Buffer** out_upload_buffer);
int device_create_shader(struct Device* device, const unsigned short* vs_path, const char* vs_main, const unsigned short* ps_path, const char* ps_main, struct Shader** out_shader);
int device_create_pipeline_state_object(struct Device* device, struct Pipeline_State_Object_Descriptor descriptor, struct Pipeline_State_Object** out_pipeline_state_object);
int device_create_fence(struct Device* device, struct Fence** out_fence);
struct Allocation_Info 
{
    unsigned long long size;
    unsigned long long alignment;
};
struct Allocation_Info device_get_allocation_info(struct Device* device, struct Buffer_Descriptor buffer_description);

void command_queue_destroy(struct Command_Queue* command_queue);
void command_queue_execute(struct Command_Queue* command_queue, struct Command_List* command_lists[], size_t command_lists_count);

void swapchain_destroy(struct Swapchain* swapchain);
int swapchain_create_backbuffers(struct Swapchain* swapchain, struct Device* device, struct Descriptor_Set* rtv_descriptor_set, struct Render_Target_View** out_rtvs);
int swapchain_get_current_backbuffer_index(struct Swapchain* swapchain);
int swapchain_present(struct Swapchain* swapchain);
struct Swapchain_Descriptor swapchain_get_descriptor(struct Swapchain* swapchain);

void command_list_destroy(struct Command_List* command_list);
void command_list_reset(struct Command_List* command_list);
void command_list_set_pipeline_state_object(struct Command_List* command_list, struct Pipeline_State_Object* pipeline_state_object);
void command_list_set_shader(struct Command_List* command_list, struct Shader* shader);
void command_list_set_viewport(struct Command_List* command_list, struct Viewport viewport);
void command_list_set_scissor_rect(struct Command_List* command_list, struct Rect scissor_rect);
void command_list_set_render_targets(struct Command_List* command_list, struct Render_Target_View* render_targets[], int render_targets_count, struct Depth_Stencil_View* opt_depth_stencil_view/* = 0*/);
void command_list_clear_render_target(struct Command_List* command_list, struct Render_Target_View* render_target, float clear_color[4]);
void command_list_clear_depth_target(struct Command_List* command_list, struct Depth_Stencil_View* depth_stencil_view, float depth, int should_clear_stencil, unsigned char stencil);
void command_list_set_vertex_buffer(struct Command_List* command_list, struct Buffer* vertex_buffer, size_t size, size_t stride);
void command_list_set_index_buffer(struct Command_List* command_list, struct Buffer* index_buffer, size_t size, enum FORMAT format);
void command_list_set_constant_buffer(struct Command_List* command_list, struct Constant_Buffer_View* constant_buffer_view, unsigned int root_parameter_index);
void command_list_set_texture_buffer(struct Command_List* command_list, struct Shader_Resource_View* shader_resource_view, unsigned int root_parameter_index);
void command_list_set_descriptor_set(struct Command_List* command_list, struct Descriptor_Set** descriptor_set_array, size_t descriptor_set_count);
void command_list_set_primitive_topology(struct Command_List* command_list, enum PRIMITIVE_TOPOLOGY primitive_topology);
void command_list_draw_instanced(struct Command_List* command_list, size_t vertex_count_per_instance, size_t instance_count, size_t start_vertex_location, size_t start_instance_location);
void command_list_draw_indexed_instanced(struct Command_List* command_list, size_t index_count_per_instance, size_t instance_count, size_t start_index_location, size_t start_instance_location, size_t base_vertex_location);
void command_list_copy_upload_buffer_to_buffer(struct Command_List* command_list, struct Upload_Buffer* src, struct Buffer* dst);
void command_list_set_buffer_state(struct Command_List* command_list, struct Buffer* buffer, enum RESOURCE_STATE to_state);
void* command_list_map_buffer(struct Command_List* command_list, struct Buffer* buffer);
void command_list_unmap_buffer(struct Command_List* command_list, struct Buffer* buffer);
int command_list_close(struct Command_List* command_list);

void descriptor_set_destroy(struct Descriptor_Set* descriptor_set);

void* buffer_map(struct Buffer* buffer);
void buffer_unmap(struct Buffer* buffer);
void buffer_destroy(struct Buffer* buffer);
struct Buffer_Descriptor buffer_get_descriptor(struct Buffer* buffer);
void buffer_set_name(struct Buffer* buffer, const char* name);

void upload_buffer_destroy(struct Upload_Buffer* upload_buffer);
void* upload_buffer_map(struct Upload_Buffer* upload_buffer);
void upload_buffer_unmap(struct Upload_Buffer* upload_buffer);

struct Shader_Resource_View_Descriptor
{
    enum FORMAT format;
    enum BUFFER_TYPE buffer_type;
    union
    {
        struct 
        {
            size_t element_count;
            size_t element_stride_bytes;
        } buffer;
        struct 
        {
            size_t mip_level_count;
        } texture2d;
    } buffer_info;
};
struct Shader_Resource_View;
void device_create_shader_resource_view(struct Device* device, struct Shader_Resource_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Shader_Resource_View** out_shader_resource_view);
void shader_resource_view_destroy(struct Shader_Resource_View* shader_resource_view);
struct Buffer* shader_resource_view_get_buffer(struct Shader_Resource_View* shader_resource_view);

struct Constant_Buffer_View_Descriptor
{
    size_t size_bytes;
};
struct Constant_Buffer_View;
void device_create_constant_buffer_view(struct Device* device, struct Constant_Buffer_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Constant_Buffer_View** out_constant_buffer_view);
void constant_buffer_view_destroy(struct Constant_Buffer_View* constant_buffer_view);
struct Buffer* constant_buffer_view_get_buffer(struct Constant_Buffer_View* constant_buffer_view);

struct Depth_Stencil_View_Descriptor
{
    enum FORMAT format;
};
struct Depth_Stencil_View;
void device_create_depth_stencil_view(struct Device* device, struct Depth_Stencil_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Depth_Stencil_View** out_depth_stencil_view);
void depth_stencil_view_destroy(struct Depth_Stencil_View* depth_stencil_view);
struct Buffer* depth_stencil_view_get_buffer(struct Depth_Stencil_View* depth_stencil_view);

struct Render_Target_View_Descriptor
{
    enum FORMAT format;
};
struct Render_Target_View;
void device_create_render_target_view(struct Device* device, struct Render_Target_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Render_Target_View** out_render_target_view);
void render_target_view_destroy(struct Render_Target_View* render_target_view);
struct Buffer* render_target_view_get_buffer(struct Render_Target_View* render_target_view);

void pipeline_state_object_destroy(struct Pipeline_State_Object* pipeline_state_object);

void fence_destroy(struct Fence* fence);
unsigned long long fence_signal(struct Fence* fence, struct Command_Queue* command_queue);
void fence_wait_for_completion(struct Fence* fence);
int fence_is_completed(struct Fence* fence);
unsigned long long fence_get_completed_value(struct Fence* fence);

#endif