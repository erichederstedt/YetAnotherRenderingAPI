#include "yara.h"
#include "yara_d3d12.h"

#pragma comment( lib, "d3dcompiler.lib" )
#pragma comment( lib, "d3d12.lib" )
#pragma comment( lib, "dxgi.lib" )
#pragma comment (lib, "dxguid.lib")
#pragma comment (lib, "Ole32.lib")
#pragma comment (lib, "dxcompiler.lib")

#include <stdio.h>
#include <memory.h>
void* alloc(size_t size)
{
    void* allocation = malloc(size);
    memset(allocation, 0, size);
    return allocation;
}

void lr_memcpy(void* dst, void* src, size_t size) // left to right memcpy
{
    for (size_t i = 0; i < size; i++)
    {
        ((char*)dst)[i] = ((char*)src)[i];
    }
}
void rl_memcpy(void* dst, void* src, size_t size) // right to left memcpy
{
    for (size_t i = 0; i < size; i++)
    {
        ((char*)dst)[i] = ((char*)src)[i];
    }
}

Mutex mutex_create()
{
    struct Mutex mutex = {
        .mutex = CreateMutex(NULL, FALSE, NULL)
    };
    return mutex;
}
void mutex_lock(Mutex* mutex)
{
    DWORD waitResult = WaitForSingleObject(mutex->mutex, INFINITE);
    if (waitResult != WAIT_OBJECT_0)
    {
        exit(-1);
    }
}
void mutex_unlock(Mutex* mutex)
{
    if (!ReleaseMutex(mutex->mutex))
    {
        exit(-1);
    }
}
void mutex_destroy(Mutex* mutex)
{
    CloseHandle(mutex->mutex);
}

#define MAP_INITIAL_CAPACITY 64
#define MAP_LOAD_FACTOR      0.75
HashMap *map_create(void) {
    HashMap *m  = malloc(sizeof *m);
    m->capacity = MAP_INITIAL_CAPACITY;
    m->count    = 0;
    m->entries  = calloc(m->capacity, sizeof(Entry));
    return m;
}
void map_resize(HashMap *m) {
    size_t  new_cap     = m->capacity * 2;
    Entry  *new_entries = calloc(new_cap, sizeof(Entry));

    // Rehash all occupied entries into new array
    for (size_t i = 0; i < m->capacity; i++) {
        Entry *e = &m->entries[i];
        if (!e->occupied) continue;

        size_t j = hash_ptr(e->key, new_cap);
        while (new_entries[j].occupied)
            j = (j + 1) & (new_cap - 1);  // Linear probe
        new_entries[j] = *e;
    }

    free(m->entries);
    m->entries  = new_entries;
    m->capacity = new_cap;
}
void map_set(HashMap *m, void *ptr, void *value) {
    if ((double)m->count / (double)m->capacity > MAP_LOAD_FACTOR)
        map_resize(m);

    uintptr_t key = (uintptr_t)ptr;
    size_t i = hash_ptr(key, m->capacity);

    while (m->entries[i].occupied) {
        if (m->entries[i].key == key) {
            m->entries[i].value = value;  // Update existing
            return;
        }
        i = (i + 1) & (m->capacity - 1);
    }

    m->entries[i] = (Entry){ .key = key, .value = value, .occupied = TRUE };
    m->count++;
}
void *map_get(HashMap *m, void *ptr) {
    uintptr_t key = (uintptr_t)ptr;
    size_t i = hash_ptr(key, m->capacity);

    while (m->entries[i].occupied) {
        if (m->entries[i].key == key)
            return m->entries[i].value;
        i = (i + 1) & (m->capacity - 1);
    }
    return NULL;
}
void map_reset(HashMap *m) {
    memset(m->entries, 0, m->capacity * sizeof(Entry));
    m->count = 0;
}
void map_free(HashMap *m) {
    free(m->entries);
    free(m);
}

// #include <dxcapi.h>
int device_create(struct Device** out_device)
{
    *out_device = alloc(sizeof(struct Device));

    #if 0
    ID3D12Debug1* debug;
    D3D12GetDebugInterface(&IID_ID3D12Debug1, &debug);
    ID3D12Debug1_EnableDebugLayer(debug);
    ID3D12Debug1_SetEnableGPUBasedValidation(debug, TRUE);
    ID3D12Debug1_Release(debug);
    #endif

    D3D12CreateDevice(0, D3D_FEATURE_LEVEL_12_0, &IID_ID3D12Device, &(*out_device)->device);
    CreateDXGIFactory2(0, &IID_IDXGIFactory2, &(*out_device)->factory);

    (*out_device)->command_list_allocator = command_list_allocator_create(*out_device);
    (*out_device)->mutex = mutex_create();
    (*out_device)->destroyed_objects_size = 16;
    (*out_device)->destroyed_objects = alloc(sizeof(struct Accessed_Object) * (*out_device)->destroyed_objects_size);
    
    device_create_fence(*out_device, &(*out_device)->main_fence);

    (*out_device)->delayed_free_queue = delayed_queue_create();

    return 0;
}

unsigned long long accessed_object_get_releasable_object_count(struct Accessed_Object accessed_object)
{
    return *(unsigned long long*)(accessed_object.object);
}
unsigned long long accessed_object_get_last_fence_value(struct Accessed_Object accessed_object)
{
    char* object = (char*)accessed_object.object;
    object += sizeof(unsigned long long);
    object += sizeof(IUnknown*) * accessed_object_get_releasable_object_count(accessed_object);
    return *(unsigned long long*)(object);
}
void accessed_object_set_last_fence_value(struct Accessed_Object accessed_object, unsigned long long last_fence_value)
{
    char* object = (char*)accessed_object.object;
    object += 8;
    int fuckMe1 = sizeof(IUnknown*);
    unsigned long long fuckMe2 = accessed_object_get_releasable_object_count(accessed_object);
    IUnknown** fuckme3 = accessed_object_get_releasable_object(accessed_object, 0); fuckme3;
    object += fuckMe1 * fuckMe2;
    *(unsigned long long*)(object) = last_fence_value;
}
IUnknown** accessed_object_get_releasable_object(struct Accessed_Object accessed_object, int index)
{
    unsigned long long releasable_object_count = accessed_object_get_releasable_object_count(accessed_object);
    if (index >= releasable_object_count)
        return 0;

    char* object = (char*)accessed_object.object;
    object += 8;
    IUnknown** releasable_object = (IUnknown**)object;
    releasable_object += index;
    return releasable_object;
}
unsigned long long accessed_object_get_ref_count(struct Accessed_Object accessed_object)
{
    char* object = (char*)accessed_object.object;
    object += sizeof(unsigned long long);
    object += sizeof(IUnknown*) * accessed_object_get_releasable_object_count(accessed_object);
    object += sizeof(unsigned long long);
    return *(unsigned long long*)(object);
}
void accessed_object_inc_ref_count(struct Accessed_Object accessed_object)
{
    char* object = (char*)accessed_object.object;
    object += sizeof(unsigned long long);
    object += sizeof(IUnknown*) * accessed_object_get_releasable_object_count(accessed_object);
    object += sizeof(unsigned long long);
    unsigned long long* ref_count = (unsigned long long*)(object);
    *ref_count += 1;
}
void accessed_object_dec_ref_count(struct Accessed_Object accessed_object)
{
    if (accessed_object_get_ref_count(accessed_object) == 0)
        return;

    char* object = (char*)accessed_object.object;
    object += sizeof(unsigned long long);
    object += sizeof(IUnknown*) * accessed_object_get_releasable_object_count(accessed_object);
    object += sizeof(unsigned long long);
    unsigned long long* ref_count = (unsigned long long*)(object);
    *ref_count -= 1;
}

void device_destroy(struct Device* device)
{
    ID3D12Device_Release(device->device);
    IDXGIFactory2_Release(device->factory);
    free(device);
}
int device_create_command_queue(struct Device* device, struct Command_Queue** out_command_queue)
{
    if (device->graphics_queue)
    {
        printf("Error: Cannot create more than one graphics queue");
        return 1;
    }
    *out_command_queue = alloc(sizeof(struct Command_Queue));

    D3D12_COMMAND_QUEUE_DESC command_queue_desc = {
        .Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
        .Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
        .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
        .NodeMask = 0
    };
    ID3D12Device_CreateCommandQueue(device->device, &command_queue_desc, &IID_ID3D12CommandQueue, &(*out_command_queue)->command_queue);
    (*out_command_queue)->device = device;
    device->graphics_queue = *out_command_queue;
    return 0;
}
int device_create_swapchain(struct Device* device, struct Command_Queue* command_queue, struct Swapchain_Descriptor swapchain_descriptor, struct Swapchain** out_swapchain)
{
    *out_swapchain = alloc(sizeof(struct Swapchain));

    DXGI_SWAP_CHAIN_DESC1 d3d12_swapchain_description = {
        .Width = 0, // uses window width
        .Height = 0, // uses window height
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .Stereo = FALSE,
        .SampleDesc.Count = 1, // Single sample per pixel
        .SampleDesc.Quality = 0,
        .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
        .BufferCount = (UINT)swapchain_descriptor.backbuffer_count,
        .Scaling = DXGI_SCALING_STRETCH,
        .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
        .AlphaMode = DXGI_ALPHA_MODE_IGNORE,
        .Flags = 0//DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING
    };
    IDXGISwapChain1 *swapchain1 = 0;
    IDXGIFactory2_CreateSwapChainForHwnd(device->factory, (IUnknown*)command_queue->command_queue, (HWND)swapchain_descriptor.window, &d3d12_swapchain_description, 0, 0, &swapchain1);
    IDXGISwapChain1_QueryInterface(swapchain1, &IID_IDXGISwapChain3, &(*out_swapchain)->swapchain);
    (*out_swapchain)->swapchain_descriptor = swapchain_descriptor;
    (*out_swapchain)->fences = alloc(sizeof(struct Fence*) * swapchain_descriptor.backbuffer_count);
    for (size_t i = 0; i < swapchain_descriptor.backbuffer_count; i++)
    {
        device_create_fence(device, &(*out_swapchain)->fences[i]);
        fence_signal((*out_swapchain)->fences[i], command_queue);
    }
    (*out_swapchain)->command_queue = command_queue;

    return 0;
}
struct Command_List_Allocation* device_create_command_list_allocation(struct Device* device)
{
    struct Command_List_Allocation* command_list_allocation = alloc(sizeof(struct Command_List_Allocation));
    ID3D12Device_CreateCommandAllocator(device->device, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator, &(command_list_allocation)->command_allocator);
    ID3D12Device_CreateCommandList(device->device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, (command_list_allocation)->command_allocator, 0, &IID_ID3D12CommandList, &(command_list_allocation)->command_list);
    ID3D12GraphicsCommandList_Close((command_list_allocation)->command_list);
    return command_list_allocation;
}
int device_create_command_list(struct Device* device, struct Command_List** out_command_list)
{
    *out_command_list = alloc(sizeof(struct Command_List));

    #if USE_HASHMAP
    (*out_command_list)->buffer_states_map = map_create();
    #endif
    (*out_command_list)->buffer_states_size = 16;
    (*out_command_list)->buffer_states = alloc(sizeof(struct Buffer_State) * (*out_command_list)->buffer_states_size);
    (*out_command_list)->required_buffer_states_size = 16;
    (*out_command_list)->required_buffer_states = alloc(sizeof(struct Buffer_State) * (*out_command_list)->required_buffer_states_size);

    (*out_command_list)->accessed_objects_size = 32;
    (*out_command_list)->accessed_objects = alloc(sizeof(struct Accessed_Object) * (*out_command_list)->accessed_objects_size);
    
    (*out_command_list)->device = device;

    return 0;
}
int device_create_descriptor_set(struct Device* device, enum DESCRIPTOR_TYPE descriptor_type, size_t descriptor_count, struct Descriptor_Set** out_descriptor_set)
{
    *out_descriptor_set = alloc(sizeof(struct Descriptor_Set));
    (*out_descriptor_set)->releasable_objects = 1;
    (*out_descriptor_set)->ref_count = 1;

    D3D12_DESCRIPTOR_HEAP_DESC descriptor_heap_description = {
        .NumDescriptors = (UINT)descriptor_count,
        .Flags = (descriptor_type == DESCRIPTOR_TYPE_CBV_SRV_UAV || descriptor_type == DESCRIPTOR_TYPE_SAMPLER) ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
        .NodeMask = 0,
        .Type = to_d3d12_descriptor_type[descriptor_type]
    };
    ID3D12Device_CreateDescriptorHeap(device->device, &descriptor_heap_description, &IID_ID3D12DescriptorHeap, &(*out_descriptor_set)->descriptor_heap);
    (*out_descriptor_set)->descriptor_size = ID3D12Device_GetDescriptorHandleIncrementSize(device->device, descriptor_heap_description.Type);
    (*out_descriptor_set)->descriptor_heap_type = descriptor_heap_description.Type;
    
    return 0;
}
D3D12_RESOURCE_DESC to_d3d12_resource_desc(struct Buffer_Descriptor* buffer_description)
{
    D3D12_RESOURCE_DESC resource_desc = {
        .Alignment = 0,
        .Width = (UINT64)buffer_description->width,
        .Height = (UINT)buffer_description->height,
        .DepthOrArraySize = (UINT16)max(buffer_description->array_count, 1),
        .MipLevels = (UINT16)max(buffer_description->mip_count, 1),
        .Format = to_d3d12_format[buffer_description->format],
        .SampleDesc.Count = 1,
        .Layout = (buffer_description->buffer_type != BUFFER_TYPE_BUFFER) ? D3D12_TEXTURE_LAYOUT_UNKNOWN : D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
        .Flags = D3D12_RESOURCE_FLAG_NONE,
        .Dimension = to_d3d12_resource_dimension[buffer_description->buffer_type]
    };

    int uav = 0;
    int dsv = 0;
    int rtv = 0;
    for (size_t i = 0; i < buffer_description->bind_types_count; i++)
    {
        switch (buffer_description->bind_types[i])
        {
        case BIND_TYPE_UAV:
            uav = 1;
            break;
        case BIND_TYPE_DSV:
            dsv = 1;
            break;
        case BIND_TYPE_RTV:
            rtv = 1;
            break;
        }
    }
    if (rtv)
        resource_desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (uav)
        resource_desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    if (dsv)
        resource_desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    return resource_desc;
}
int device_create_buffer(struct Device* device, struct Buffer_Descriptor buffer_description, struct Buffer** out_buffer)
{
    *out_buffer = alloc(sizeof(struct Buffer));
    (*out_buffer)->device = device;
    (*out_buffer)->releasable_objects = 1;
    (*out_buffer)->ref_count = 1;
    (*out_buffer)->size = device_get_allocation_info(device, buffer_description).size;
    (*out_buffer)->buffer_type = buffer_description.buffer_type;
    (*out_buffer)->buffer_usage = buffer_description.buffer_usage;

    D3D12_HEAP_PROPERTIES heap_properties = {
        .Type = D3D12_HEAP_TYPE_DEFAULT
    };
    switch (buffer_description.buffer_usage)
    {
    case BUFFER_USAGE_STATIC:
        heap_properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        break;
    case BUFFER_USAGE_DYNAMIC:
        if (/*CHECK IF GPU_UPLOAD AVAILABLE*/FALSE) // TODO(Eric): Fix this after upgrading to Win11
        {
            heap_properties.Type = D3D12_HEAP_TYPE_GPU_UPLOAD;
        }
        else
        {
            heap_properties.Type = D3D12_HEAP_TYPE_UPLOAD;
        }
        break;
    }

    D3D12_RESOURCE_DESC resource_desc = to_d3d12_resource_desc(&buffer_description);
    D3D12_CLEAR_VALUE* ptrClearValue = 0;
    D3D12_CLEAR_VALUE clearValue = {0};
    if (resource_desc.Flags & (D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL))
    {
        ptrClearValue = &clearValue;
        clearValue.Format = resource_desc.Format;
        clearValue.DepthStencil.Depth = 1.0f;

        if (buffer_description.buffer_usage == BUFFER_USAGE_DYNAMIC)
        {
            printf("Error: All dynamic resources have to be read only");
            free(*out_buffer);
            *out_buffer = 0;
            return 1;
        }
    }

    D3D12_RESOURCE_STATES state = to_d3d12_resource_state[RESOURCE_STATE_COPY_DEST];
    (*out_buffer)->last_known_state = RESOURCE_STATE_COPY_DEST;
    if (buffer_description.buffer_usage == BUFFER_USAGE_DYNAMIC)
    {
        state = D3D12_RESOURCE_STATE_GENERIC_READ;
        (*out_buffer)->last_known_state = RESOURCE_STATE_UNKNOWN;
    }

    HRESULT result = ID3D12Device_CreateCommittedResource(device->device, &heap_properties, D3D12_HEAP_FLAG_NONE, &resource_desc, state, ptrClearValue, &IID_ID3D12Resource, &(*out_buffer)->resource);
    result;
    (*out_buffer)->subresource_count = resource_desc.MipLevels * resource_desc.DepthOrArraySize;
    #if !USE_HASHMAP
    (*out_buffer)->buffer_state_index_cache_size = 16;
    (*out_buffer)->buffer_state_index_cache = alloc(sizeof(struct Buffer_State_Index) * (*out_buffer)->buffer_state_index_cache_size);
    #endif
    
    return 0;
}
int device_create_upload_buffer(struct Device* device, void* opt_data, unsigned long long data_size, struct Upload_Buffer** out_upload_buffer)
{
    *out_upload_buffer = alloc(sizeof(struct Upload_Buffer));
    (*out_upload_buffer)->releasable_objects = 1;
    (*out_upload_buffer)->ref_count = 1;

    (*out_upload_buffer)->device = device;
    (*out_upload_buffer)->intermediate_buffer = alloc(data_size);

    D3D12_HEAP_PROPERTIES UploadHeapProperties = {
        .Type = D3D12_HEAP_TYPE_UPLOAD,
        .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
        .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN
    };
    D3D12_RESOURCE_DESC ResourceDesc = {
        .Dimension = to_d3d12_resource_dimension[BUFFER_TYPE_BUFFER],
        .Alignment = 0, 
        .Width = (UINT64)data_size,
        .Height = 1,
        .DepthOrArraySize = 1,
        .MipLevels = 1,
        .Format = to_d3d12_format[FORMAT_UNKNOWN],
        .SampleDesc.Count = 1,
        .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
        .Flags = D3D12_RESOURCE_FLAG_NONE
    };
    ID3D12Device_CreateCommittedResource(device->device, &UploadHeapProperties, D3D12_HEAP_FLAG_NONE, &ResourceDesc, D3D12_RESOURCE_STATE_GENERIC_READ, 0, &IID_ID3D12Resource, &(*out_upload_buffer)->resource);

    if (opt_data)
    {
        void* mapped = upload_buffer_map(*out_upload_buffer);
        memcpy(mapped, opt_data, data_size);
        upload_buffer_unmap(*out_upload_buffer);
    }

    return 0;
}
int device_create_shader(struct Device* device, const unsigned short* vs_path, const char* vs_main, const unsigned short* ps_path, const char* ps_main, struct Shader** out_shader)
{
    // D3D12_ROOT_SIGNATURE_DESC RootSignatureDesc = {
    //     .NumParameters = 0,
    //     .pParameters = 0,
    //     .NumStaticSamplers = 0,
    //     .pStaticSamplers = 0,
    //     .Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT
    // };
    // D3D12SerializeRootSignature(&RootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1_0, &(*out_shader)->signature_blob, 0);
    // ID3D12Device_CreateRootSignature(device->device, 0, ID3DBlob_GetBufferPointer((*out_shader)->signature_blob),  ID3DBlob_GetBufferSize((*out_shader)->signature_blob), &IID_ID3D12RootSignature, &(*out_shader)->root_signature);
    
    ID3DBlob* error_blob = 0;
    ID3DBlob* vs_code_blob = 0;
    ID3DBlob* ps_code_blob = 0;
    HRESULT vs_error = D3DCompileFromFile(vs_path, 0, D3D_COMPILE_STANDARD_FILE_INCLUDE, vs_main, "vs_5_0", D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION, 0, &vs_code_blob, &error_blob); // D3DCOMPILE_OPTIMIZATION_LEVEL3
    if (error_blob)
        printf("VS Error - %s\n", (char*)error_blob->lpVtbl->GetBufferPointer(error_blob));
    if (FAILED(vs_error))
        return 1;
    HRESULT ps_error = D3DCompileFromFile(ps_path, 0, D3D_COMPILE_STANDARD_FILE_INCLUDE, ps_main, "ps_5_0", D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION, 0, &ps_code_blob, &error_blob);
    if (error_blob)
        printf("PS Error - %s\n", (char*)error_blob->lpVtbl->GetBufferPointer(error_blob));
    if (FAILED(ps_error))
        return 1;

    *out_shader = alloc(sizeof(struct Shader));
    (*out_shader)->releasable_objects = 4;
    (*out_shader)->ref_count = 1;

    (*out_shader)->vs_code_blob = vs_code_blob;
    (*out_shader)->ps_code_blob = ps_code_blob;

    HRESULT hr = D3DGetBlobPart(ID3DBlob_GetBufferPointer((*out_shader)->vs_code_blob), ID3DBlob_GetBufferSize((*out_shader)->vs_code_blob), D3D_BLOB_ROOT_SIGNATURE, 0, &(*out_shader)->signature_blob);
    if (FAILED(hr))
    {
        D3D12_ROOT_SIGNATURE_DESC RootSignatureDesc = {
            .NumParameters = 0,
            .pParameters = 0,
            .NumStaticSamplers = 0,
            .pStaticSamplers = 0,
            .Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT
        };
        D3D12SerializeRootSignature(&RootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1_0, &(*out_shader)->signature_blob, 0);
        ID3D12Device_CreateRootSignature(device->device, 0, ID3DBlob_GetBufferPointer((*out_shader)->signature_blob),  ID3DBlob_GetBufferSize((*out_shader)->signature_blob), &IID_ID3D12RootSignature, &(*out_shader)->root_signature);
    }
    else
    {
        ID3D12Device_CreateRootSignature(device->device, 0, ID3DBlob_GetBufferPointer((*out_shader)->signature_blob),  ID3DBlob_GetBufferSize((*out_shader)->signature_blob), &IID_ID3D12RootSignature, &(*out_shader)->root_signature);
    }

    return 0;
}
int device_create_pipeline_state_object(struct Device* device, struct Pipeline_State_Object_Descriptor descriptor, struct Pipeline_State_Object** out_pipeline_state_object)
{
    *out_pipeline_state_object = alloc(sizeof(struct Pipeline_State_Object));
    (*out_pipeline_state_object)->releasable_objects = 1;
    (*out_pipeline_state_object)->ref_count = 1;

    D3D12_INPUT_ELEMENT_DESC* input_elements = _alloca(sizeof(D3D12_INPUT_ELEMENT_DESC) * descriptor.input_element_descriptors_count);
    for (unsigned int i = 0; i < descriptor.input_element_descriptors_count; i++)
    {
        input_elements[i] = (D3D12_INPUT_ELEMENT_DESC){ 
            .SemanticName = descriptor.input_element_descriptors[i].element_binding.name,
            .SemanticIndex = descriptor.input_element_descriptors[i].element_index,
            .Format = to_d3d12_format[descriptor.input_element_descriptors[i].format],
            .InputSlot = descriptor.input_element_descriptors[i].buffer_index,
            .AlignedByteOffset = descriptor.input_element_descriptors[i].offset,
            .InputSlotClass = to_d3d12_input_classification[descriptor.input_element_descriptors[i].element_classification],
            .InstanceDataStepRate = descriptor.input_element_descriptors[i].instance_rate,
        };
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC d3d12_pipeline_state_object_description = {
        .pRootSignature = descriptor.shader->root_signature,
        .VS = { ID3DBlob_GetBufferPointer(descriptor.shader->vs_code_blob), ID3DBlob_GetBufferSize(descriptor.shader->vs_code_blob)},
        .PS = { ID3DBlob_GetBufferPointer(descriptor.shader->ps_code_blob), ID3DBlob_GetBufferSize(descriptor.shader->ps_code_blob)},
        .BlendState.AlphaToCoverageEnable = descriptor.blend_descriptor.alpha_to_coverage_enable,
        .BlendState.IndependentBlendEnable = descriptor.blend_descriptor.independent_blend_enable,
        .SampleMask = descriptor.sample_mask,
        .RasterizerState = {
            .FillMode = to_d3d12_fill_mode[descriptor.rasterizer_descriptor.fill_mode],
            .CullMode = to_d3d12_cull_mode[descriptor.rasterizer_descriptor.cull_mode],
            .FrontCounterClockwise = descriptor.rasterizer_descriptor.front_counter_clockwise,
            .DepthBias = descriptor.rasterizer_descriptor.depth_bias,
            .DepthBiasClamp = descriptor.rasterizer_descriptor.depth_bias_clamp,
            .SlopeScaledDepthBias = descriptor.rasterizer_descriptor.slope_scaled_depth_bias,
            .DepthClipEnable = descriptor.rasterizer_descriptor.depth_clip_enable,
            .MultisampleEnable = descriptor.rasterizer_descriptor.multisample_enable,
            .AntialiasedLineEnable = descriptor.rasterizer_descriptor.antialiased_line_enable,
            .ForcedSampleCount = descriptor.rasterizer_descriptor.forced_sample_count,
            .ConservativeRaster = to_d3d12_conservative_rasterization_mode[descriptor.rasterizer_descriptor.conservative_raster],
        },
        .DepthStencilState = {
            .DepthEnable = descriptor.depth_stencil_descriptor.depth_enable,
            .DepthWriteMask = to_d3d12_depth_write_mask[descriptor.depth_stencil_descriptor.depth_write_mask],
            .DepthFunc = to_d3d12_comparison_func[descriptor.depth_stencil_descriptor.depth_func],
            .StencilEnable = descriptor.depth_stencil_descriptor.stencil_enable,
            .StencilReadMask = descriptor.depth_stencil_descriptor.stencil_read_mask,
            .StencilWriteMask = descriptor.depth_stencil_descriptor.stencil_write_mask,
            .FrontFace = {
                .StencilFailOp = to_d3d12_stencil_op[descriptor.depth_stencil_descriptor.front_face_op.stencil_fail_op],
                .StencilDepthFailOp = to_d3d12_stencil_op[descriptor.depth_stencil_descriptor.front_face_op.stencil_depth_fail_op],
                .StencilPassOp = to_d3d12_stencil_op[descriptor.depth_stencil_descriptor.front_face_op.stencil_pass_op],
                .StencilFunc = to_d3d12_comparison_func[descriptor.depth_stencil_descriptor.front_face_op.stencil_func],
            },
            .BackFace = {
                .StencilFailOp = to_d3d12_stencil_op[descriptor.depth_stencil_descriptor.back_face_op.stencil_fail_op],
                .StencilDepthFailOp = to_d3d12_stencil_op[descriptor.depth_stencil_descriptor.back_face_op.stencil_depth_fail_op],
                .StencilPassOp = to_d3d12_stencil_op[descriptor.depth_stencil_descriptor.back_face_op.stencil_pass_op],
                .StencilFunc = to_d3d12_comparison_func[descriptor.depth_stencil_descriptor.back_face_op.stencil_func],
            },
        },
        .InputLayout.pInputElementDescs = input_elements,
        .InputLayout.NumElements = descriptor.input_element_descriptors_count,
        .PrimitiveTopologyType = to_d3d12_primitive_topology_type[descriptor.primitive_topology_type],
        .NumRenderTargets = descriptor.render_target_count,
        .DSVFormat = to_d3d12_format[descriptor.depth_stencil_format],
        .SampleDesc = {
            .Count = descriptor.sample_descriptor.count,
            .Quality = descriptor.sample_descriptor.quality,
        },
        .Flags = D3D12_PIPELINE_STATE_FLAG_NONE,
    };
    
    for (int i = 0; i < 8; ++i)
    {
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].BlendEnable = descriptor.blend_descriptor.render_target_blend_descriptors[i].blend_enable;
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].LogicOpEnable = descriptor.blend_descriptor.render_target_blend_descriptors[i].logic_op_enable;
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].SrcBlend = to_d3d12_blend[descriptor.blend_descriptor.render_target_blend_descriptors[i].src_blend_type];
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].DestBlend = to_d3d12_blend[descriptor.blend_descriptor.render_target_blend_descriptors[i].dest_blend_type];
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].BlendOp = to_d3d12_blend_op[descriptor.blend_descriptor.render_target_blend_descriptors[i].blend_op];
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].SrcBlendAlpha = to_d3d12_blend[descriptor.blend_descriptor.render_target_blend_descriptors[i].src_blend_type_alpha];
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].DestBlendAlpha = to_d3d12_blend[descriptor.blend_descriptor.render_target_blend_descriptors[i].dest_blend_type_alpha];
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].BlendOpAlpha = to_d3d12_blend_op[descriptor.blend_descriptor.render_target_blend_descriptors[i].blend_op_alpha];
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].LogicOp = to_d3d12_logic_op[descriptor.blend_descriptor.render_target_blend_descriptors[i].logic_op];
        d3d12_pipeline_state_object_description.BlendState.RenderTarget[i].RenderTargetWriteMask = descriptor.blend_descriptor.render_target_blend_descriptors[i].render_target_write_mask;
        
        d3d12_pipeline_state_object_description.RTVFormats[i] = to_d3d12_format[descriptor.render_target_formats[i]];
    }
    ID3D12Device_CreateGraphicsPipelineState(device->device, &d3d12_pipeline_state_object_description, &IID_ID3D12PipelineState, &(*out_pipeline_state_object)->pipeline_state_object);

    return 0;
}
int device_create_fence(struct Device* device, struct Fence** out_fence)
{
    *out_fence = alloc(sizeof(struct Fence));
    (*out_fence)->releasable_objects = 1;
    (*out_fence)->ref_count = 1;

    ID3D12Device_CreateFence(device->device, (*out_fence)->value, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, &(*out_fence)->fence);
    (*out_fence)->event = CreateEventA(0, 0, FALSE, 0);
    
    return 0;
}
void device_release_destroyed_objects(struct Device* device)
{
    if (device->destroyed_objects_count == 0)
        return;

    size_t objects_to_release = 0;
    while ((objects_to_release < device->destroyed_objects_count) && (fence_get_completed_value(device->main_fence) >= accessed_object_get_last_fence_value(device->destroyed_objects[objects_to_release])))
    {
        struct Accessed_Object accessed_object = device->destroyed_objects[objects_to_release];
        for (int i = 0; i < accessed_object_get_releasable_object_count(accessed_object); i++)
        {
            IUnknown** object = accessed_object_get_releasable_object(accessed_object, i);
            IUnknown_Release(*object);
            *object = 0;
        }
        free(accessed_object.object);
        
        objects_to_release++;
    }
    device_pop_destroyed_objects(device, objects_to_release);
}
void device_append_destroyed_objects(struct Device* device, struct Accessed_Object accessed_object)
{
    accessed_object_dec_ref_count(accessed_object);
    unsigned long long ref_count = accessed_object_get_ref_count(accessed_object);
    if (ref_count != 0)
        return;

    if(device->destroyed_objects_count == device->destroyed_objects_size)
    {
        struct Accessed_Object* new_buffer = alloc(sizeof(struct Accessed_Object) * device->destroyed_objects_size * 2);
        memcpy(new_buffer, device->destroyed_objects, sizeof(struct Accessed_Object) * device->destroyed_objects_size);
        device->destroyed_objects = new_buffer;
        device->destroyed_objects_size *= 2;
    }

    device->destroyed_objects[device->destroyed_objects_count++] = accessed_object;

    device_release_destroyed_objects(device);
}
void device_pop_destroyed_objects(struct Device* device, size_t pop_count)
{
    if (pop_count == 0)
        return;

    size_t move_count = device->destroyed_objects_count - pop_count;
    lr_memcpy(device->destroyed_objects, device->destroyed_objects + pop_count, sizeof(struct Accessed_Object) * move_count);
    device->destroyed_objects_count -= pop_count;
}
struct Allocation_Info device_get_allocation_info(struct Device* device, struct Buffer_Descriptor buffer_description)
{
    D3D12_RESOURCE_DESC resource_desc = to_d3d12_resource_desc(&buffer_description);
    D3D12_RESOURCE_ALLOCATION_INFO allocation_info = {0};
    ID3D12Device_GetResourceAllocationInfo((device->device), &allocation_info, 0, 1, &resource_desc);
    return (struct Allocation_Info){
        .size = allocation_info.SizeInBytes,
        .alignment = allocation_info.Alignment,
    };
}

void command_queue_destroy(struct Command_Queue* command_queue);
void command_queue_execute(struct Command_Queue* command_queue, struct Command_List* command_lists[], size_t command_lists_count)
{
    mutex_lock(&command_queue->device->mutex);
    ID3D12CommandList** d3d12_command_lists = _alloca(sizeof(ID3D12CommandList*) * (command_lists_count * 2));

    struct Command_List_Allocation** resource_barrier_command_lists = _alloca(sizeof(struct Command_List_Allocation*) * command_lists_count);
    size_t resource_barrier_command_lists_count = 0;

    size_t command_lists_to_execute = 0;
    for (size_t i = 0; i < command_lists_count; i++)
    {
        struct Command_List* command_list = command_lists[i];

        if(command_list->required_buffer_states_count > 0)
        { // Process requried resource barriers
            struct Command_List_Allocation* resource_barrier_command_list = command_list_allocator_alloc(&command_queue->device->command_list_allocator);
            ID3D12CommandAllocator_Reset(resource_barrier_command_list->command_allocator);
            ID3D12GraphicsCommandList_Reset(resource_barrier_command_list->command_list, resource_barrier_command_list->command_allocator, 0);

            for (size_t j = 0; j < command_list->required_buffer_states_count; j++)
            {
                struct Buffer* buffer = command_list->required_buffer_states[j].buffer;
                enum RESOURCE_STATE to_state = command_list->required_buffer_states[j].state;

                if (buffer->last_known_state == to_state)
                    continue;

                D3D12_RESOURCE_BARRIER* resource_barriers = _alloca(sizeof(D3D12_RESOURCE_BARRIER) * buffer->subresource_count);
                for (unsigned int subresource = 0; subresource < buffer->subresource_count; subresource++)
                {
                    resource_barriers[subresource].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                    resource_barriers[subresource].Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
                    resource_barriers[subresource].Transition.pResource = buffer->resource;
                    resource_barriers[subresource].Transition.Subresource = subresource;
                    resource_barriers[subresource].Transition.StateBefore = to_d3d12_resource_state[buffer->last_known_state];
                    resource_barriers[subresource].Transition.StateAfter = to_d3d12_resource_state[to_state];
                }
                #if 0
                D3D12_RESOURCE_BARRIER resource_barrier = {
                    .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
                    .Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
                    .Transition.pResource = buffer->resource,
                    .Transition.StateBefore = to_d3d12_resource_state[buffer->last_known_state],
                    .Transition.StateAfter = to_d3d12_resource_state[to_state]
                };
                #endif
                ID3D12GraphicsCommandList_ResourceBarrier(resource_barrier_command_list->command_list, buffer->subresource_count, resource_barriers);
                buffer->last_known_state = to_state;
            }

            ID3D12GraphicsCommandList_Close(resource_barrier_command_list->command_list);
            d3d12_command_lists[command_lists_to_execute++] = (ID3D12CommandList*)resource_barrier_command_list->command_list;
            resource_barrier_command_lists[resource_barrier_command_lists_count++] = resource_barrier_command_list;
        }

        for (size_t j = 0; j < command_list->buffer_states_count; j++)
        {
            struct Buffer_State* buffer_state = &command_list->buffer_states[j];
            buffer_state->buffer->last_known_state = buffer_state->state;
        }
        
        d3d12_command_lists[command_lists_to_execute++] = (ID3D12CommandList*)command_list->command_list_allocation->command_list;
    }
    
    ID3D12CommandQueue_ExecuteCommandLists(command_queue->command_queue, (UINT)command_lists_to_execute, d3d12_command_lists);
    
    unsigned long long fence_value = fence_signal(command_queue->device->main_fence, command_queue);
    for (size_t i = 0; i < command_lists_count; i++)
    {
        command_lists[i]->command_list_allocation->fence_value = fence_value;
        command_lists[i]->command_list_allocation->is_allocated = 0;
        command_lists[i]->command_list_allocation = 0;
    }
    for (size_t i = 0; i < resource_barrier_command_lists_count; i++)
    {
        resource_barrier_command_lists[i]->fence_value = fence_value;
        resource_barrier_command_lists[i]->is_allocated = 0;
    }
    for (size_t i = 0; i < command_lists_count; i++)
    {
        struct Command_List* command_list = command_lists[i];
        for (size_t j = 0; j < command_list->accessed_objects_count; j++)
        {
            struct Accessed_Object accessed_object = command_list->accessed_objects[j];
            accessed_object_set_last_fence_value(accessed_object, fence_value);
            
            device_append_destroyed_objects(command_queue->device, accessed_object);
        }
    }
    device_delayed_free_queue_update(command_queue->device);
    
    mutex_unlock(&command_queue->device->mutex);
}

void swapchain_destroy(struct Swapchain* swapchain);
int swapchain_create_backbuffers(struct Swapchain* swapchain, struct Device* device, struct Descriptor_Set* rtv_descriptor_set, struct Render_Target_View** out_rtvs)
{
    memset(out_rtvs, 0, sizeof(struct Render_Target_View*) * swapchain->swapchain_descriptor.backbuffer_count);

    for (unsigned int i = 0; i < swapchain->swapchain_descriptor.backbuffer_count; i++)
    {
        struct Buffer* buffer = alloc(sizeof(struct Buffer));

        buffer->last_known_state = RESOURCE_STATE_PRESENT;
        buffer->device = device;
        buffer->releasable_objects = 1;
        buffer->ref_count = 1;
        buffer->subresource_count = 1;
        #if !USE_HASHMAP
        buffer->buffer_state_index_cache_size = 16;
        buffer->buffer_state_index_cache = alloc(sizeof(struct Buffer_State_Index) * buffer->buffer_state_index_cache_size);
        #endif
        IDXGISwapChain3_GetBuffer(swapchain->swapchain, i, &IID_ID3D12Resource, &buffer->resource);

        device_create_render_target_view(device, 0, rtv_descriptor_set, buffer, &out_rtvs[i]);
    }

    return 0;
}
int swapchain_get_current_backbuffer_index(struct Swapchain* swapchain)
{
    return IDXGISwapChain3_GetCurrentBackBufferIndex(swapchain->swapchain);
}
int swapchain_present(struct Swapchain* swapchain)
{
    IDXGISwapChain3_Present(swapchain->swapchain, 0, 0); // DXGI_PRESENT_ALLOW_TEARING

    device_release_destroyed_objects(swapchain->command_queue->device);

    int next_frame_index = (swapchain->frame + 1) % swapchain->swapchain_descriptor.backbuffer_count;
    fence_signal(swapchain->fences[swapchain->frame], swapchain->command_queue);
    fence_wait_for_completion(swapchain->fences[next_frame_index]);
    swapchain->frame = next_frame_index;

    return 0;
}
struct Swapchain_Descriptor swapchain_get_descriptor(struct Swapchain* swapchain)
{
    DXGI_SWAP_CHAIN_DESC1 d3d12_swapchain_description = {0};
    IDXGISwapChain3_GetDesc1(swapchain->swapchain, &d3d12_swapchain_description);

    return (struct Swapchain_Descriptor){
        .backbuffer_count = d3d12_swapchain_description.BufferCount,
        .window = 0,
        .format = to_yara_format[d3d12_swapchain_description.Format],
        .width = (unsigned long long)d3d12_swapchain_description.Width,
        .height = (unsigned long long)d3d12_swapchain_description.Height,
    };
}

void command_list_destroy(struct Command_List* command_list);
void command_list_reset(struct Command_List* command_list)
{
    command_list->command_list_allocation = command_list_allocator_alloc(&command_list->device->command_list_allocator);
    ID3D12CommandAllocator_Reset(command_list->command_list_allocation->command_allocator);
    ID3D12GraphicsCommandList_Reset(command_list->command_list_allocation->command_list, command_list->command_list_allocation->command_allocator, 0);

    #if USE_HASHMAP
    map_reset(command_list->buffer_states_map);
    #else
    for (size_t i = 0; i < command_list->buffer_states_count; i++)
    {
        buffer_remove_buffer_state_cache(command_list->buffer_states[i].buffer, command_list);
    }
    #endif
    
    command_list->buffer_states_count = 0;
    command_list->required_buffer_states_count = 0;
    command_list->accessed_objects_count = 0;
}
void command_list_set_pipeline_state_object(struct Command_List* command_list, struct Pipeline_State_Object* pipeline_state_object)
{
    ID3D12GraphicsCommandList_SetPipelineState(command_list->command_list_allocation->command_list, pipeline_state_object->pipeline_state_object);
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(pipeline_state_object));
}
void command_list_set_shader(struct Command_List* command_list, struct Shader* shader)
{
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(command_list->command_list_allocation->command_list, shader->root_signature);
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(shader));
}
void command_list_set_viewport(struct Command_List* command_list, struct Viewport viewport)
{
    D3D12_VIEWPORT d3d12_viewport = {
        .TopLeftX = viewport.x,
        .TopLeftY = viewport.y,
        .Width = viewport.width,
        .Height = viewport.height,
        .MinDepth = viewport.min_depth,
        .MaxDepth = viewport.max_depth
    };
    ID3D12GraphicsCommandList_RSSetViewports(command_list->command_list_allocation->command_list, 1, &d3d12_viewport);
}
void command_list_set_scissor_rect(struct Command_List* command_list, struct Rect scissor_rect)
{
    D3D12_RECT d3d12_scissor_rect = {
        .left = scissor_rect.left,
        .top = scissor_rect.top,
        .right = scissor_rect.right,
        .bottom = scissor_rect.bottom
    };
    ID3D12GraphicsCommandList_RSSetScissorRects(command_list->command_list_allocation->command_list, 1, &d3d12_scissor_rect);
}
void command_list_set_render_targets(struct Command_List* command_list, struct Render_Target_View* render_targets[], int render_targets_count, struct Depth_Stencil_View* opt_depth_stencil_view)
{
    D3D12_CPU_DESCRIPTOR_HANDLE* handles = _alloca(sizeof(D3D12_CPU_DESCRIPTOR_HANDLE) * render_targets_count);
    for (int i = 0; i < render_targets_count; i++)
    {
        command_list_set_buffer_state(command_list, render_targets[i]->buffer, RESOURCE_STATE_RENDER_TARGET);
        handles[i] = render_targets[i]->handle.cpu_descriptor_handle;
        command_list_append_accessed_object(command_list, ACCESSED_OBJECT(render_targets[i]));
    }
    
    ID3D12GraphicsCommandList_OMSetRenderTargets(command_list->command_list_allocation->command_list, render_targets_count, (const D3D12_CPU_DESCRIPTOR_HANDLE*)handles, 0, (const D3D12_CPU_DESCRIPTOR_HANDLE*)(opt_depth_stencil_view ? &opt_depth_stencil_view->handle.cpu_descriptor_handle : 0));
}
void command_list_clear_render_target(struct Command_List* command_list, struct Render_Target_View* render_target, float clear_color[4])
{
    command_list_set_buffer_state(command_list, render_target->buffer, RESOURCE_STATE_RENDER_TARGET);
    ID3D12GraphicsCommandList_ClearRenderTargetView(command_list->command_list_allocation->command_list, render_target->handle.cpu_descriptor_handle, clear_color, 0, 0);
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(render_target));
}
void command_list_clear_depth_target(struct Command_List* command_list, struct Depth_Stencil_View* depth_stencil_view, float depth, int should_clear_stencil, unsigned char stencil)
{
    command_list_set_buffer_state(command_list, depth_stencil_view->buffer, RESOURCE_STATE_DEPTH);

    D3D12_CLEAR_FLAGS clear_flags = D3D12_CLEAR_FLAG_DEPTH;
    if (should_clear_stencil)
        clear_flags |= D3D12_CLEAR_FLAG_STENCIL;

    ID3D12GraphicsCommandList_ClearDepthStencilView(command_list->command_list_allocation->command_list, depth_stencil_view->handle.cpu_descriptor_handle, clear_flags, depth, stencil, 0, 0);
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(depth_stencil_view));
}
void command_list_set_vertex_buffer(struct Command_List* command_list, struct Buffer* vertex_buffer, size_t size, size_t stride)
{
    command_list_set_buffer_state(command_list, vertex_buffer, RESOURCE_STATE_VERTEX_BUFFER);
    D3D12_VERTEX_BUFFER_VIEW vertex_buffer_view = {
        .BufferLocation = ID3D12Resource_GetGPUVirtualAddress(vertex_buffer->resource),
        .SizeInBytes = (UINT)size,
        .StrideInBytes = (UINT)stride
    };
    ID3D12GraphicsCommandList_IASetVertexBuffers(command_list->command_list_allocation->command_list, 0, 1, &vertex_buffer_view);
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(vertex_buffer));
}
void command_list_set_index_buffer(struct Command_List* command_list, struct Buffer* index_buffer, size_t size, enum FORMAT format)
{
    command_list_set_buffer_state(command_list, index_buffer, RESOURCE_STATE_INDEX_BUFFER);
    D3D12_INDEX_BUFFER_VIEW index_buffer_view = {
        .BufferLocation = ID3D12Resource_GetGPUVirtualAddress(index_buffer->resource),
        .SizeInBytes = (UINT)size,
        .Format = to_d3d12_format[format]
    };
    ID3D12GraphicsCommandList_IASetIndexBuffer(command_list->command_list_allocation->command_list, &index_buffer_view);
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(index_buffer));
}
void command_list_set_constant_buffer(struct Command_List* command_list, struct Constant_Buffer_View* constant_buffer_view, unsigned int root_parameter_index)
{
    command_list_set_buffer_state(command_list, constant_buffer_view->buffer, RESOURCE_STATE_CONSTANT_BUFFER);
    ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(command_list->command_list_allocation->command_list, root_parameter_index, ID3D12Resource_GetGPUVirtualAddress(constant_buffer_view->buffer->resource));
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(constant_buffer_view->buffer));
}
void command_list_set_texture_buffer(struct Command_List* command_list, struct Shader_Resource_View* shader_resource_view, unsigned int root_parameter_index)
{
    command_list_set_buffer_state(command_list, shader_resource_view->buffer, RESOURCE_STATE_STRUCTURED_BUFFER);
    // ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(command_list->command_list_allocation->command_list, root_parameter_index, ID3D12Resource_GetGPUVirtualAddress(texture_buffer->resource));
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(command_list->command_list_allocation->command_list, root_parameter_index, shader_resource_view->handle.gpu_descriptor_handle);
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(shader_resource_view->buffer));
}
void command_list_set_descriptor_set(struct Command_List* command_list, struct Descriptor_Set** descriptor_set_array, size_t descriptor_set_count)
{
    ID3D12DescriptorHeap** descriptor_heaps = _alloca(sizeof(ID3D12DescriptorHeap*) * descriptor_set_count);
    for (size_t i = 0; i < descriptor_set_count; i++)
    {
        descriptor_heaps[i] = descriptor_set_array[i]->descriptor_heap;
    }
    
    ID3D12GraphicsCommandList_SetDescriptorHeaps(command_list->command_list_allocation->command_list, (UINT)descriptor_set_count, descriptor_heaps);
}
void command_list_set_primitive_topology(struct Command_List* command_list, enum PRIMITIVE_TOPOLOGY primitive_topology)
{
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(command_list->command_list_allocation->command_list, to_d3d12_primitive_topology[primitive_topology]);
}
void command_list_draw_instanced(struct Command_List* command_list, size_t vertex_count_per_instance, size_t instance_count, size_t start_vertex_location, size_t start_instance_location)
{
    ID3D12GraphicsCommandList_DrawInstanced(command_list->command_list_allocation->command_list, (UINT)vertex_count_per_instance, (UINT)instance_count, (UINT)start_vertex_location, (UINT)start_instance_location);
}
void command_list_draw_indexed_instanced(struct Command_List* command_list, size_t index_count_per_instance, size_t instance_count, size_t start_index_location, size_t start_instance_location, size_t base_vertex_location)
{
    ID3D12GraphicsCommandList_DrawIndexedInstanced(command_list->command_list_allocation->command_list, (UINT)index_count_per_instance, (UINT)instance_count, (UINT)start_index_location, (UINT)base_vertex_location, (UINT)start_instance_location);
}
void command_list_copy_upload_buffer_to_buffer(struct Command_List* command_list, struct Upload_Buffer* src, struct Buffer* dst)
{
    command_list_set_buffer_state(command_list, dst, RESOURCE_STATE_COPY_DEST);

    D3D12_RESOURCE_DESC desc = {0};
    ID3D12Resource_GetDesc(dst->resource, &desc);

    {
        D3D12_RANGE read_range = {0};
        void *mapped_address = 0;
        ID3D12Resource_Map(src->resource, 0, &read_range, &mapped_address);
        copy_unpack(mapped_address, src->intermediate_buffer, desc);
        ID3D12Resource_Unmap(src->resource, 0, 0);
    }

    if (dst->buffer_type == BUFFER_TYPE_BUFFER)
    {
        ID3D12GraphicsCommandList_CopyBufferRegion(command_list->command_list_allocation->command_list, dst->resource, 0, src->resource, 0, desc.Width);
    }
    else
    {
        UINT subresource_count = desc.MipLevels * desc.DepthOrArraySize;
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT* footprints = _alloca(sizeof(D3D12_PLACED_SUBRESOURCE_FOOTPRINT) * subresource_count);
        UINT* num_rows = _alloca(sizeof(UINT)* subresource_count);
        UINT64* row_sizes = _alloca(sizeof(UINT64)* subresource_count);
        UINT64 total_size;

        ID3D12Device_GetCopyableFootprints(
            command_list->device->device,
            &desc,
            0,
            subresource_count,
            0,
            footprints,
            num_rows,
            row_sizes,
            &total_size
        );

        for (UINT subresource = 0; subresource < subresource_count; subresource++) {
            D3D12_TEXTURE_COPY_LOCATION src_loc = {
                .pResource        = src->resource,
                .Type             = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
                .PlacedFootprint  = footprints[subresource],
            };

            D3D12_TEXTURE_COPY_LOCATION dst_loc = {
                .pResource        = dst->resource,
                .Type             = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
                .SubresourceIndex = subresource,
            };

            ID3D12GraphicsCommandList_CopyTextureRegion(
                command_list->command_list_allocation->command_list,
                &dst_loc,
                0, 0, 0,
                &src_loc,
                NULL
            );
        }
    }
    
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(dst));
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(src));
}
int find_buffer_state_index(struct Command_List* command_list, struct Buffer* buffer)
{
    #if 0
    for (int i = 0; i < command_list->buffer_states_count; i++)
    {
        if (command_list->buffer_states[i].buffer == buffer)
        {
            return i;
        }
    }
    #endif
    #if USE_HASHMAP
    void* ptr = map_get(command_list->buffer_states_map, buffer);
    if (ptr == NULL)
        return -1;
    else
        return (int)(unsigned long long)ptr;
    #else
    return buffer_get_buffer_state_cache(buffer, command_list);
    #endif
}
void command_list_set_buffer_state(struct Command_List* command_list, struct Buffer* buffer, enum RESOURCE_STATE to_state)
{
    if (buffer->buffer_usage == BUFFER_USAGE_DYNAMIC)
        return;
    int buffer_state_index = find_buffer_state_index(command_list, buffer);
    if (buffer_state_index == -1)
    { // Handle buffer not being registered.
        command_list_append_required_buffer_state(command_list, (struct Buffer_State){ buffer, to_state });
        command_list_append_buffer_state(command_list, (struct Buffer_State){ buffer, to_state });
        return;
    }
    
    if (command_list->buffer_states[buffer_state_index].state == to_state)
        return;
    
    D3D12_RESOURCE_BARRIER* resource_barriers = _alloca(sizeof(D3D12_RESOURCE_BARRIER) * buffer->subresource_count);
    for (unsigned int subresource = 0; subresource < buffer->subresource_count; subresource++)
    {
        resource_barriers[subresource].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        resource_barriers[subresource].Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
        resource_barriers[subresource].Transition.pResource = buffer->resource;
        resource_barriers[subresource].Transition.Subresource = subresource;
        resource_barriers[subresource].Transition.StateBefore = to_d3d12_resource_state[command_list->buffer_states[buffer_state_index].state];
        resource_barriers[subresource].Transition.StateAfter = to_d3d12_resource_state[to_state];
    }
    
    #if 0
    D3D12_RESOURCE_BARRIER resource_barriers[] = {
        {
            .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
            .Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE,
            .Transition.pResource = buffer->resource,
            .Transition.Subresource = 0,
            .Transition.StateBefore = to_d3d12_resource_state[command_list->buffer_states[buffer_state_index].state],
            .Transition.StateAfter = to_d3d12_resource_state[to_state]
        }
    };
    #endif
    ID3D12GraphicsCommandList_ResourceBarrier(command_list->command_list_allocation->command_list, buffer->subresource_count, resource_barriers);
    command_list->buffer_states[buffer_state_index].state = to_state;
    command_list_append_accessed_object(command_list, ACCESSED_OBJECT(buffer));
}
void* command_list_map_buffer(struct Command_List* command_list, struct Buffer* buffer)
{
    buffer->mapped_buffer = mega_alloc(command_list->device, buffer->size);
    return upload_buffer_map(buffer->mapped_buffer.upload_buffer);
}
void command_list_unmap_buffer(struct Command_List* command_list, struct Buffer* buffer)
{
    upload_buffer_unmap(buffer->mapped_buffer.upload_buffer);
    command_list_copy_upload_buffer_to_buffer(command_list, buffer->mapped_buffer.upload_buffer, buffer);

    command_list->device->delayed_free_queue;
    delayed_queue_push_back(&command_list->device->delayed_free_queue, &buffer->mapped_buffer);
}
int command_list_close(struct Command_List* command_list)
{
    ID3D12GraphicsCommandList_Close(command_list->command_list_allocation->command_list);
    return 0;
}
void command_list_append_buffer_state(struct Command_List* command_list, struct Buffer_State buffer_state)
{
    if(command_list->buffer_states_count == command_list->buffer_states_size)
    {
        struct Buffer_State* new_buffer = alloc(sizeof(struct Buffer_State) * command_list->buffer_states_size * 2);
        memcpy(new_buffer, command_list->buffer_states, sizeof(struct Buffer_State) * command_list->buffer_states_size);
        command_list->buffer_states = new_buffer;
        command_list->buffer_states_size *= 2;
    }

    size_t index = command_list->buffer_states_count++;
    command_list->buffer_states[index] = buffer_state;
    #if USE_HASHMAP
    map_set(command_list->buffer_states_map, buffer_state.buffer, (void*)index);
    #else
    buffer_append_buffer_state_cache(buffer_state.buffer, command_list, (int)index);
    #endif
}
void command_list_append_required_buffer_state(struct Command_List* command_list, struct Buffer_State buffer_state)
{
    if(command_list->required_buffer_states_count == command_list->required_buffer_states_size)
    {
        struct Buffer_State* new_buffer = alloc(sizeof(struct Buffer_State) * command_list->required_buffer_states_size * 2);
        memcpy(new_buffer, command_list->required_buffer_states, sizeof(struct Buffer_State) * command_list->required_buffer_states_size);
        command_list->required_buffer_states = new_buffer;
        command_list->required_buffer_states_size *= 2;
    }

    command_list->required_buffer_states[command_list->required_buffer_states_count++] = buffer_state;
}
void command_list_append_accessed_object(struct Command_List* command_list, struct Accessed_Object buffer)
{
    if(command_list->accessed_objects_count == command_list->accessed_objects_size)
    {
        struct Accessed_Object* new_buffer = alloc(sizeof(struct Accessed_Object) * command_list->accessed_objects_size * 2);
        memcpy(new_buffer, command_list->accessed_objects, sizeof(struct Accessed_Object) * command_list->accessed_objects_size);
        command_list->accessed_objects = new_buffer;
        command_list->accessed_objects_size *= 2;
    }

    command_list->accessed_objects[command_list->accessed_objects_count++] = buffer;
    accessed_object_inc_ref_count(buffer);
}

void descriptor_set_destroy(struct Descriptor_Set* descriptor_set);
struct Descriptor_Handle descriptor_set_alloc(struct Descriptor_Set* descriptor_set)
{
    struct Descriptor_Handle handle = {0};
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(descriptor_set->descriptor_heap, &handle.cpu_descriptor_handle);
    handle.cpu_descriptor_handle.ptr += descriptor_set->descriptor_count * descriptor_set->descriptor_size;
    
    ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(descriptor_set->descriptor_heap, &handle.gpu_descriptor_handle);
    handle.gpu_descriptor_handle.ptr += descriptor_set->descriptor_count * descriptor_set->descriptor_size;  
    descriptor_set->descriptor_count++;
    return handle;
}

void* buffer_map(struct Buffer* buffer)
{
    void* buffer_ptr = 0;
    switch (buffer->buffer_usage)
    {
    case BUFFER_USAGE_STATIC:
        if (!buffer->buffer_map_info.upload_command_list)
            device_create_command_list(buffer->device, &buffer->buffer_map_info.upload_command_list);
        
        command_list_reset(buffer->buffer_map_info.upload_command_list);
        buffer_ptr = command_list_map_buffer(buffer->buffer_map_info.upload_command_list, buffer);
        break;
    case BUFFER_USAGE_DYNAMIC:
        if (!buffer->buffer_map_info.dynamic_info.intermediate_buffer)
            buffer->buffer_map_info.dynamic_info.intermediate_buffer = alloc(buffer->size);
        
        buffer_ptr = buffer->buffer_map_info.dynamic_info.intermediate_buffer;
        break;
    }

    return buffer_ptr;
}
void buffer_unmap(struct Buffer* buffer)
{
    switch (buffer->buffer_usage)
    {
    case BUFFER_USAGE_STATIC:
        command_list_unmap_buffer(buffer->buffer_map_info.upload_command_list, buffer);
        command_list_close(buffer->buffer_map_info.upload_command_list);
        command_queue_execute(buffer->device->graphics_queue, &buffer->buffer_map_info.upload_command_list, 1);
        break;
    case BUFFER_USAGE_DYNAMIC:
        D3D12_RESOURCE_DESC desc = {0};
        ID3D12Resource_GetDesc(buffer->resource, &desc);
        {
            D3D12_RANGE read_range = {0};
            if (!buffer->buffer_map_info.dynamic_info.persistant_map)
                ID3D12Resource_Map(buffer->resource, 0, &read_range, &buffer->buffer_map_info.dynamic_info.persistant_map);
            copy_unpack(buffer->buffer_map_info.dynamic_info.persistant_map, buffer->buffer_map_info.dynamic_info.intermediate_buffer, desc);
            // ID3D12Resource_Unmap(buffer->resource, 0, 0);
        }
        break;
    }
}
void buffer_destroy(struct Buffer* buffer)
{
    device_append_destroyed_objects(buffer->device, ACCESSED_OBJECT(buffer));
}
struct Buffer_Descriptor buffer_get_descriptor(struct Buffer* buffer)
{
    D3D12_RESOURCE_DESC resource_description = {0};
    ID3D12Resource_GetDesc(buffer->resource, &resource_description);

    return (struct Buffer_Descriptor){
        .width = (long long)resource_description.Width,
        .height = (long long)resource_description.Height
    };
}
void buffer_set_name(struct Buffer* buffer, const char* name)
{
    wchar_t* w_name = calloc(strlen(name)+1, sizeof(wchar_t));
    mbstowcs(w_name, name, strlen(name));
    ID3D12Resource_SetName(buffer->resource, w_name);
}
#if !USE_HASHMAP
void buffer_resize_buffer_state_cache(struct Buffer* buffer)
{
    unsigned long long new_buffer_state_index_cache_size = buffer->buffer_state_index_cache_size * 2;
    struct Buffer_State_Index* new_buffer_state_index_cache = alloc(sizeof(struct Buffer_State_Index) * new_buffer_state_index_cache_size);
    memcpy(new_buffer_state_index_cache, buffer->buffer_state_index_cache, sizeof(struct Buffer_State_Index) * buffer->buffer_state_index_cache_size);
    free(buffer->buffer_state_index_cache);
    buffer->buffer_state_index_cache = new_buffer_state_index_cache;
    buffer->buffer_state_index_cache_size = new_buffer_state_index_cache_size;
}
void buffer_append_buffer_state_cache(struct Buffer* buffer, struct Command_List* command_list, int index)
{
    buffer->buffer_state_index_cache[buffer->buffer_state_index_cache_count++] = (struct Buffer_State_Index){ command_list, index };
    if (buffer->buffer_state_index_cache_count >= buffer->buffer_state_index_cache_size)
        buffer_resize_buffer_state_cache(buffer);
}
int buffer_get_buffer_state_cache(struct Buffer* buffer, struct Command_List* command_list)
{
    if (buffer->buffer_state_index_cache_count == 0)
        return -1;
    
    for (size_t i = 0; i < buffer->buffer_state_index_cache_count; i++)
    {
        if (command_list == buffer->buffer_state_index_cache[i].command_list)
        {
            return buffer->buffer_state_index_cache[i].index;
        }
    }
    
    return -1;
}
int buffer_remove_buffer_state_cache(struct Buffer* buffer, struct Command_List* command_list)
{
    if (buffer->buffer_state_index_cache_count == 0)
        return -1;
    
    for (size_t i = 0; i < buffer->buffer_state_index_cache_count; i++)
    {
        if (command_list == buffer->buffer_state_index_cache[i].command_list)
        {
            int index = buffer->buffer_state_index_cache[i].index;
            buffer->buffer_state_index_cache[i] = buffer->buffer_state_index_cache[--buffer->buffer_state_index_cache_count];
            return index;
        }
    }
    
    return -1;
}
#endif

void upload_buffer_destroy(struct Upload_Buffer* upload_buffer)
{
    device_append_destroyed_objects(upload_buffer->device, ACCESSED_OBJECT(upload_buffer));
}
void* upload_buffer_map(struct Upload_Buffer* upload_buffer)
{
    return upload_buffer->intermediate_buffer;
}
void upload_buffer_unmap(struct Upload_Buffer* upload_buffer)
{
    upload_buffer;
}

void device_create_shader_resource_view(struct Device* device, struct Shader_Resource_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Shader_Resource_View** out_shader_resource_view)
{
    (*out_shader_resource_view) = alloc(sizeof(struct Shader_Resource_View));
    (*out_shader_resource_view)->releasable_objects = 0;
    (*out_shader_resource_view)->ref_count = 1;
    (*out_shader_resource_view)->handle = descriptor_set_alloc(descriptor_set);
    (*out_shader_resource_view)->buffer = buffer;
    (*out_shader_resource_view)->device = device;

    D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc = {0};
    srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;

    if (opt_descriptor)
    {
        srv_desc.Format = to_d3d12_format[opt_descriptor->format];
        D3D12_SRV_DIMENSION to_d3d12_srv_dimension[_BUFFER_TYPE_COUNT] = {
            D3D12_SRV_DIMENSION_BUFFER,
            D3D12_SRV_DIMENSION_TEXTURE2D
        };
        srv_desc.ViewDimension = to_d3d12_srv_dimension[opt_descriptor->buffer_type];

        switch (opt_descriptor->buffer_type)
        {
        case BUFFER_TYPE_BUFFER:
            srv_desc.Buffer.NumElements = (UINT)opt_descriptor->buffer_info.buffer.element_count;
            srv_desc.Buffer.StructureByteStride = (UINT)opt_descriptor->buffer_info.buffer.element_stride_bytes;
            break;
        case BUFFER_TYPE_TEXTRUE2D:
            srv_desc.Texture2D.MipLevels = (UINT)opt_descriptor->buffer_info.texture2d.mip_level_count;
            break;
        }
    }
    
    ID3D12Device_CreateShaderResourceView(device->device, buffer->resource, opt_descriptor ? &srv_desc : 0, (*out_shader_resource_view)->handle.cpu_descriptor_handle);
    // TODO: Add ref on buffer
}
void shader_resource_view_destroy(struct Shader_Resource_View* shader_resource_view)
{
    device_append_destroyed_objects(shader_resource_view->device, ACCESSED_OBJECT(shader_resource_view));
    // TODO: Dec ref on buffer
}
struct Buffer* shader_resource_view_get_buffer(struct Shader_Resource_View* shader_resource_view)
{
    return shader_resource_view->buffer;
}

void device_create_constant_buffer_view(struct Device* device, struct Constant_Buffer_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Constant_Buffer_View** out_constant_buffer_view)
{
    (*out_constant_buffer_view) = alloc(sizeof(struct Constant_Buffer_View));
    (*out_constant_buffer_view)->releasable_objects = 0;
    (*out_constant_buffer_view)->ref_count = 1;
    (*out_constant_buffer_view)->handle = descriptor_set_alloc(descriptor_set);
    (*out_constant_buffer_view)->buffer = buffer;
    (*out_constant_buffer_view)->device = device;

    D3D12_CONSTANT_BUFFER_VIEW_DESC cbv_desc = {0};
    if (opt_descriptor)
    {
        cbv_desc.BufferLocation = ID3D12Resource_GetGPUVirtualAddress(buffer->resource);
        cbv_desc.SizeInBytes = (UINT)opt_descriptor->size_bytes;
    }
    
    ID3D12Device_CreateConstantBufferView(device->device, opt_descriptor ? &cbv_desc : 0, (*out_constant_buffer_view)->handle.cpu_descriptor_handle);
    // TODO: Add ref on buffer
}
void constant_buffer_view_destroy(struct Constant_Buffer_View* constant_buffer_view)
{
    device_append_destroyed_objects(constant_buffer_view->device, ACCESSED_OBJECT(constant_buffer_view));
    // TODO: Dec ref on buffer
}
struct Buffer* constant_buffer_view_get_buffer(struct Constant_Buffer_View* constant_buffer_view)
{
    return constant_buffer_view->buffer;
}

void device_create_depth_stencil_view(struct Device* device, struct Depth_Stencil_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Depth_Stencil_View** out_depth_stencil_view)
{
    (*out_depth_stencil_view) = alloc(sizeof(struct Depth_Stencil_View));
    (*out_depth_stencil_view)->releasable_objects = 0;
    (*out_depth_stencil_view)->ref_count = 1;
    (*out_depth_stencil_view)->handle = descriptor_set_alloc(descriptor_set);
    (*out_depth_stencil_view)->buffer = buffer;
    (*out_depth_stencil_view)->device = device;

    D3D12_DEPTH_STENCIL_VIEW_DESC dsv_desc = {0};
    if (opt_descriptor)
    {
        dsv_desc.Format = to_d3d12_format[opt_descriptor->format];
    }
    
    ID3D12Device_CreateDepthStencilView(device->device, buffer->resource, opt_descriptor ? &dsv_desc : 0, (*out_depth_stencil_view)->handle.cpu_descriptor_handle);
    // TODO: Add ref on buffer
}
void depth_stencil_view_destroy(struct Depth_Stencil_View* depth_stencil_view)
{
    device_append_destroyed_objects(depth_stencil_view->device, ACCESSED_OBJECT(depth_stencil_view));
    // TODO: Dec ref on buffer
}
struct Buffer* depth_stencil_view_get_buffer(struct Depth_Stencil_View* depth_stencil_view)
{
    return depth_stencil_view->buffer;
}

void device_create_render_target_view(struct Device* device, struct Render_Target_View_Descriptor* opt_descriptor, struct Descriptor_Set* descriptor_set, struct Buffer* buffer, struct Render_Target_View** out_render_target_view)
{
    (*out_render_target_view) = alloc(sizeof(struct Depth_Stencil_View));
    (*out_render_target_view)->releasable_objects = 0;
    (*out_render_target_view)->ref_count = 1;
    (*out_render_target_view)->handle = descriptor_set_alloc(descriptor_set);
    (*out_render_target_view)->buffer = buffer;
    (*out_render_target_view)->device = device;

    D3D12_RENDER_TARGET_VIEW_DESC rtv_desc = {0};
    if (opt_descriptor)
    {
        rtv_desc.Format = to_d3d12_format[opt_descriptor->format];
    }
    
    ID3D12Device_CreateRenderTargetView(device->device, buffer->resource, opt_descriptor ? &rtv_desc : 0, (*out_render_target_view)->handle.cpu_descriptor_handle);
    // TODO: Add ref on buffer
}
void render_target_view_destroy(struct Render_Target_View* render_target_view)
{
    device_append_destroyed_objects(render_target_view->device, ACCESSED_OBJECT(render_target_view));
    // TODO: Dec ref on buffer
}
struct Buffer* render_target_view_get_buffer(struct Render_Target_View* render_target_view)
{
    return render_target_view->buffer;
}

void pipeline_state_object_destroy(struct Pipeline_State_Object* pipeline_state_object);

void fence_destroy(struct Fence* fence);
unsigned long long fence_signal(struct Fence* fence, struct Command_Queue* command_queue)
{
    fence->value += 1;
    ID3D12CommandQueue_Signal(command_queue->command_queue, fence->fence, fence->value);
    return fence->value;
}
void fence_wait_for_completion(struct Fence* fence)
{
    if (fence_is_completed(fence) == 0)
    {
        ID3D12Fence_SetEventOnCompletion(fence->fence, fence->value, fence->event);
        WaitForSingleObject(fence->event, INFINITE);
    }
}
int fence_is_completed(struct Fence* fence)
{
    if (ID3D12Fence_GetCompletedValue(fence->fence) >= fence->value)
    {
        return 1;
    }

    return 0;
}
unsigned long long fence_get_completed_value(struct Fence* fence)
{
    return ID3D12Fence_GetCompletedValue(fence->fence);
}

struct Command_List_Allocator command_list_allocator_create(struct Device* device)
{
    struct Command_List_Allocator command_list_allocator = {
        .command_lists = alloc(sizeof(struct Command_List*) * 4),
        .command_lists_size = 4,
        .device = device
    };
    return command_list_allocator;
}
void command_list_allocator_increment_index(struct Command_List_Allocator* command_list_allocator)
{
    if (command_list_allocator->command_lists_count > 0)
        command_list_allocator->command_lists_index = (command_list_allocator->command_lists_index + 1) % command_list_allocator->command_lists_count;
}
struct Command_List_Allocation* command_list_allocator_alloc(struct Command_List_Allocator* command_list_allocator)
{
    mutex_lock(&command_list_allocator->device->mutex);
    if (!command_list_allocator->command_lists[command_list_allocator->command_lists_index])
    { // Handle current CL not existing.
        command_list_allocator->command_lists[command_list_allocator->command_lists_index] = device_create_command_list_allocation(command_list_allocator->device);
        struct Command_List_Allocation* command_list = command_list_allocator->command_lists[command_list_allocator->command_lists_index];
        command_list_allocator_increment_index(command_list_allocator);
        command_list_allocator->command_lists_count++;
        command_list->is_allocated = 1;
        mutex_unlock(&command_list_allocator->device->mutex);
        return command_list;
    }
    else
    { // Handle current CL existing.
        struct Command_List_Allocation* command_list = command_list_allocator->command_lists[command_list_allocator->command_lists_index];
        if (fence_get_completed_value(command_list_allocator->device->main_fence) >= command_list->fence_value && command_list->is_allocated == 0)
        { // Handle CL being available.
            command_list->is_allocated = 1;
            command_list_allocator_increment_index(command_list_allocator);
            mutex_unlock(&command_list_allocator->device->mutex);
            return command_list;
        }
        else
        { // Handle CL not being available.
            command_list_allocator_increment_index(command_list_allocator);

            if ((command_list_allocator->command_lists_count) == command_list_allocator->command_lists_size)
            { // Handle growing the command_lists buffer.
                struct Command_List_Allocation** new_buffer = alloc(sizeof(struct Command_List_Allocation*) * command_list_allocator->command_lists_size * 2);
                memcpy(new_buffer, command_list_allocator->command_lists, sizeof(struct Command_List_Allocation*) * command_list_allocator->command_lists_size);
                command_list_allocator->command_lists_size *= 2;
                free(command_list_allocator->command_lists);
                command_list_allocator->command_lists = new_buffer;
            }
            
            if (command_list_allocator->command_lists[command_list_allocator->command_lists_index])
            {
                // TODO: Switch out memmove to rl_memcpy if possible
                memmove(command_list_allocator->command_lists + command_list_allocator->command_lists_index + 1, command_list_allocator->command_lists + command_list_allocator->command_lists_index, sizeof(struct Command_List_Allocation*) * (command_list_allocator->command_lists_count - command_list_allocator->command_lists_index));
                command_list_allocator->command_lists[command_list_allocator->command_lists_index] = 0;
            }

            mutex_unlock(&command_list_allocator->device->mutex);
            return command_list_allocator_alloc(command_list_allocator);
        }
    }
}

struct Mapped_Buffer_Pool_Allocator device_create_mapped_buffer_pool_allocator(struct Device* device, size_t element_size) 
{
    return (struct Mapped_Buffer_Pool_Allocator){
        .has_init = 1,
        .device = device,
        .element_size = element_size,

        .pool = alloc(sizeof(struct Upload_Buffer*) * 2),
        .pool_count = 0,
        .pool_size = 2,
        .free_list = alloc(sizeof(size_t) * 2),
        .free_list_count = 0
    };
}
struct Mapped_Buffer mapped_buffer_alloc(struct Mapped_Buffer_Pool_Allocator* pool)
{
    size_t index = 0;
    if (pool->free_list_count)
    {
        // Handle allocating from free list
        index = pool->free_list[--pool->free_list_count];
    }
    else
    {
        if (pool->pool_count == pool->pool_size) 
        {
            // Handle resizing pool and free_list
            struct Upload_Buffer** old_pool = pool->pool;
            size_t* old_free_list = pool->free_list;
            size_t old_pool_size = pool->pool_size;

            pool->pool_size *= 2;
            pool->pool = alloc(sizeof(struct Upload_Buffer*) * pool->pool_size);
            pool->free_list = alloc(sizeof(size_t) * pool->pool_size);
            
            memcpy(pool->pool, old_pool, sizeof(struct Upload_Buffer*) * old_pool_size);
            memcpy(pool->free_list, old_free_list, sizeof(size_t) * old_pool_size);
        }
        // Handle allocating new upload buffer
        index = pool->pool_count++;
        device_create_upload_buffer(pool->device, 0, pool->element_size, &pool->pool[index]);
    }
    return (struct Mapped_Buffer){ pool->pool[index], index };
}
void mapped_buffer_free(struct Mapped_Buffer_Pool_Allocator* pool, struct Mapped_Buffer* mapped_buffer)
{
    pool->free_list[pool->free_list_count++] = mapped_buffer->index;
}

// TODO: look into https://github.com/rofrol/codeforces/blob/master/ceil_log2.c
unsigned int ceil_log2(unsigned int x) // non-libc implementation of: ceil(log2(x))
{
    int n = 0;
    unsigned int v = x - 1;

    while (v > 0)
    {
        v >>= 1;
        n++;
    }

    return n;
}
unsigned int fast_pow2(unsigned int exp)
{
    const static unsigned int cache[] = { 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536, 131072, 262144, 524288, 1048576, 2097152, 4194304, 8388608, 16777216, 33554432, 67108864 };
    return cache[exp];
}
struct Mapped_Buffer mega_alloc(struct Device* device, size_t size)
{
    unsigned int index = ceil_log2((unsigned int)size);
    if (index > MAX_MAPPED_BUFFER_POOLS) // size > MB(64) is not allowed!
    {
        struct Mapped_Buffer mapped_buffer = {0};
        device_create_upload_buffer(device, 0, size, &mapped_buffer.upload_buffer);
        mapped_buffer.index = SIZE_MAX;
        mapped_buffer.pool_index = SIZE_MAX;
        return mapped_buffer;
    }

    if (!device->mapped_buffer_pools[index].has_init)
    {
        device->mapped_buffer_pools[index] = device_create_mapped_buffer_pool_allocator(device, fast_pow2(index));
    }
    struct Mapped_Buffer_Pool_Allocator* pool_allocator = &device->mapped_buffer_pools[index];
    struct Mapped_Buffer mapped_buffer = mapped_buffer_alloc(pool_allocator);
    mapped_buffer.pool_index = index;
    return mapped_buffer;
}
void mega_free(struct Device* device, struct Mapped_Buffer* mapped_buffer)
{
    if (mapped_buffer->pool_index == SIZE_MAX && mapped_buffer->index == SIZE_MAX)
    {
        upload_buffer_destroy(mapped_buffer->upload_buffer);
        *mapped_buffer = (struct Mapped_Buffer){0};
        return;
    }

    size_t index = mapped_buffer->pool_index;
    if (index > MAX_MAPPED_BUFFER_POOLS)
        return;

    struct Mapped_Buffer_Pool_Allocator* pool_allocator = &device->mapped_buffer_pools[index];
    mapped_buffer_free(pool_allocator, mapped_buffer);
}

void device_delayed_free_queue_update(struct Device* device)
{
    struct Delayed_Queue* queue = &device->delayed_free_queue;
    while (queue->length != 0)
    {
        struct Mapped_Buffer mapped_buffer = delayed_queue_get(queue, 0);
        if (fence_get_completed_value(device->main_fence) >= mapped_buffer.upload_buffer->last_used_fence_value)
        {
            delayed_queue_pop_front(queue);
            mega_free(device, &mapped_buffer);
        }
        else
        {
            break;
        }
    }
}

struct Delayed_Queue delayed_queue_create()
{
    const unsigned int default_size = 128;
    return (struct Delayed_Queue){
        alloc(sizeof(struct Mapped_Buffer) * default_size),
        default_size,
        0,
        0
    };
}
struct Mapped_Buffer delayed_queue_get(struct Delayed_Queue* queue, unsigned int index)
{
    unsigned int real_index = (queue->start + index) % queue->size;
    return queue->buffer[real_index];
}
void delayed_queue_push_back(struct Delayed_Queue* queue, struct Mapped_Buffer* mapped_buffer)
{
    unsigned int index = (queue->start + queue->length) % queue->size;
    queue->buffer[index] = *mapped_buffer;
    queue->length++;

    if (queue->length == queue->size)
    {
        unsigned int new_size = queue->size * 2;
        struct Mapped_Buffer* new_buffer = alloc(sizeof(struct Mapped_Buffer) * new_size);
        for (unsigned int i = 0; i < queue->length; i++)
        {
            new_buffer[i] = delayed_queue_get(queue, i);
        }
        queue->start = 0;
        free(queue->buffer);
        queue->buffer = new_buffer;
        queue->size = new_size;
    }
}
// TODO: delayed_queue_push_front
struct Mapped_Buffer delayed_queue_pop_front(struct Delayed_Queue* queue)
{
    unsigned int index = queue->start;
    queue->start = (queue->start + 1) % queue->size;
    queue->length--;
    return queue->buffer[index];
}
// TODO: delayed_queue_push_back

#ifndef MAX
#define YARA_MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif
void copy_unpack(unsigned char* dst, unsigned char* src, D3D12_RESOURCE_DESC resource_desc)
{
    enum FORMAT texture_format = to_yara_format[resource_desc.Format];

    size_t read_offset = 0;
    size_t write_offset = 0;
    for (unsigned int array_element = 0; array_element < resource_desc.DepthOrArraySize; array_element++)
    {
        for (unsigned int mip = 0; mip < resource_desc.MipLevels; ++mip)
        {
            int mip_width = MAX(1, (int)resource_desc.Width >> mip);
            int mip_height = MAX(1, resource_desc.Height >> mip);
            // size_t mip_size = format_compute_mip_size(texture_format, mip_width, mip_height);
            size_t src_row_pitch = format_compute_row_pitch_size(texture_format, mip_width);
            size_t dst_row_pitch = (src_row_pitch + 255) & ~255; // align to 256

            size_t row_count = mip_height;
            if (format_is_block_compressed(texture_format))
            { // block compressed formats use block rows instead of pixel rows
                row_count = (mip_height + 3) / 4;
            }

            unsigned char* dst_mip = dst + write_offset;
            unsigned char* src_mip = src + read_offset;

            for (int row = 0; row < row_count; ++row)
            {
                memcpy(dst_mip + row * dst_row_pitch,
                    src_mip + row * src_row_pitch,
                    src_row_pitch);
            }

            read_offset  += src_row_pitch * row_count;
            write_offset += dst_row_pitch * row_count;

            // align to 512
            write_offset = (write_offset + 511) & ~511;
        }
    }
}
#ifdef YARA_MAX
#undef YARA_MAX
#undef MAX
#endif