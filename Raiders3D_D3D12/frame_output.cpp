#define WIN32_LEAN_AND_MEAN
#include "frame_output.h"
#include "software_draw.h"

#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <cstdint>
#include <cstring>

using Microsoft::WRL::ComPtr;

UCHAR* back_buffer = nullptr;
int back_lpitch = 0;

namespace {
constexpr UINT buffer_count = 2;
constexpr auto swap_format = DXGI_FORMAT_R8G8B8A8_UNORM;

UINT frame_width, frame_height;
HDC bitmap_dc;
HBITMAP bitmap;
HGDIOBJ previous_bitmap;

ComPtr<ID3D12Device> device;
ComPtr<ID3D12CommandQueue> queue;
ComPtr<IDXGISwapChain3> swap_chain;
ComPtr<ID3D12Resource> swap_buffers[buffer_count];
ComPtr<ID3D12Resource> upload;
ComPtr<ID3D12CommandAllocator> allocator;
ComPtr<ID3D12GraphicsCommandList> commands;
ComPtr<ID3D12Fence> fence;
HANDLE fence_event;
UINT64 fence_value;
D3D12_PLACED_SUBRESOURCE_FOOTPRINT upload_layout;
std::uint8_t* upload_pixels;

bool Check(HRESULT result, const char* operation)
{
    if (SUCCEEDED(result))
        return true;
    Write_Error("%s failed (HRESULT 0x%08lX)\n", operation, static_cast<unsigned long>(result));
    return false;
}

bool CreateCpuBitmap()
{
    struct {
        BITMAPINFOHEADER header;
        DWORD masks[3];
    } info = {};
    info.header.biSize = sizeof(info.header);
    info.header.biWidth = static_cast<LONG>(frame_width);
    info.header.biHeight = -static_cast<LONG>(frame_height);
    info.header.biPlanes = 1;
    info.header.biBitCount = 16;
    info.header.biCompression = BI_BITFIELDS;
    info.masks[0] = 0xf800;
    info.masks[1] = 0x07e0;
    info.masks[2] = 0x001f;

    bitmap_dc = CreateCompatibleDC(nullptr);
    if (!bitmap_dc)
        return false;
    void* pixels = nullptr;
    bitmap = CreateDIBSection(bitmap_dc, reinterpret_cast<const BITMAPINFO*>(&info),
                              DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bitmap)
        return false;
    previous_bitmap = SelectObject(bitmap_dc, bitmap);
    if (!previous_bitmap)
        return false;

    back_buffer = static_cast<UCHAR*>(pixels);
    back_lpitch = (frame_width * 2 + 3) & ~3u;
    SetBkMode(bitmap_dc, TRANSPARENT);
    return true;
}

bool CreateDeviceAndSwapChain(HWND window)
{
    ComPtr<IDXGIFactory4> factory;
    if (!Check(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)), "CreateDXGIFactory2"))
        return false;

    if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)))) {
        ComPtr<IDXGIAdapter> software_adapter;
        if (!Check(factory->EnumWarpAdapter(IID_PPV_ARGS(&software_adapter)), "EnumWarpAdapter") ||
            !Check(D3D12CreateDevice(software_adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                    IID_PPV_ARGS(&device)), "D3D12CreateDevice (WARP)"))
            return false;
        Write_Error("Direct3D 12 device: WARP\n");
    } else {
        Write_Error("Direct3D 12 device: default adapter\n");
    }

    D3D12_COMMAND_QUEUE_DESC queue_desc = {};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (!Check(device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&queue)), "CreateCommandQueue"))
        return false;

    DXGI_SWAP_CHAIN_DESC1 desc = {};
    desc.Width = frame_width;
    desc.Height = frame_height;
    desc.Format = swap_format;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = buffer_count;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    ComPtr<IDXGISwapChain1> initial_swap_chain;
    if (!Check(factory->CreateSwapChainForHwnd(queue.Get(), window, &desc, nullptr, nullptr,
                                              &initial_swap_chain), "CreateSwapChainForHwnd") ||
        !Check(factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER), "MakeWindowAssociation") ||
        !Check(initial_swap_chain.As(&swap_chain), "Query IDXGISwapChain3"))
        return false;

    for (UINT index = 0; index < buffer_count; ++index) {
        if (!Check(swap_chain->GetBuffer(index, IID_PPV_ARGS(&swap_buffers[index])), "GetBuffer"))
            return false;
    }
    return true;
}

bool CreateUploadResources()
{
    const auto target_desc = swap_buffers[0]->GetDesc();
    UINT64 upload_size = 0;
    device->GetCopyableFootprints(&target_desc, 0, 1, 0, &upload_layout,
                                 nullptr, nullptr, &upload_size);
    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = upload_size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (!Check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
                                               D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                               IID_PPV_ARGS(&upload)), "Create upload buffer"))
        return false;

    const D3D12_RANGE no_reads = {0, 0};
    void* mapped = nullptr;
    if (!Check(upload->Map(0, &no_reads, &mapped), "Map upload buffer"))
        return false;
    upload_pixels = static_cast<std::uint8_t*>(mapped);
    return true;
}

void ConvertFrame()
{
    // Both color conversion and rasterization happen on the CPU.
    GdiFlush();
    for (UINT y = 0; y < frame_height; ++y) {
        const auto* source = reinterpret_cast<const USHORT*>(back_buffer + y * back_lpitch);
        auto* target = upload_pixels + upload_layout.Offset + y * upload_layout.Footprint.RowPitch;
        for (UINT x = 0; x < frame_width; ++x) {
            const USHORT pixel = source[x];
            const UINT red = (pixel >> 11) & 31;
            const UINT green = (pixel >> 5) & 63;
            const UINT blue = pixel & 31;
            *target++ = static_cast<std::uint8_t>((red << 3) | (red >> 2));
            *target++ = static_cast<std::uint8_t>((green << 2) | (green >> 4));
            *target++ = static_cast<std::uint8_t>((blue << 3) | (blue >> 2));
            *target++ = 255;
        }
    }
}

bool WaitForCopy()
{
    // One upload buffer and allocator suffice because we wait before reusing them.
    const UINT64 value = ++fence_value;
    if (!Check(queue->Signal(fence.Get(), value), "Signal frame fence") ||
        !Check(fence->SetEventOnCompletion(value, fence_event), "Set frame fence event"))
        return false;
    if (WaitForSingleObject(fence_event, INFINITE) != WAIT_OBJECT_0)
        return false;
    return Check(device->GetDeviceRemovedReason(), "Direct3D 12 device status");
}
} // namespace

bool InitializeFrameOutput(HWND window, int width, int height)
{
    frame_width = width;
    frame_height = height;
    min_clip_x = min_clip_y = 0;
    max_clip_x = width - 1;
    max_clip_y = height - 1;

    if (!CreateCpuBitmap()) {
        Write_Error("Could not allocate the CPU framebuffer.\n");
        return false;
    }
    if (!CreateDeviceAndSwapChain(window) || !CreateUploadResources() ||
        !Check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                              IID_PPV_ARGS(&allocator)), "CreateCommandAllocator") ||
        !Check(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(),
                                         nullptr, IID_PPV_ARGS(&commands)), "CreateCommandList") ||
        !Check(commands->Close(), "Close initial command list") ||
        !Check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), "CreateFence"))
        return false;

    fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    return fence_event != nullptr;
}

void ClearFrame()
{
    std::memset(back_buffer, 0, static_cast<size_t>(back_lpitch) * frame_height);
}

void DrawFrameText(const char* text, int x, int y, COLORREF color)
{
    SetTextColor(bitmap_dc, color);
    TextOutA(bitmap_dc, x, y, text, static_cast<int>(std::strlen(text)));
}

bool PresentFrame()
{
    ConvertFrame();
    if (!Check(allocator->Reset(), "Reset command allocator") ||
        !Check(commands->Reset(allocator.Get(), nullptr), "Reset command list"))
        return false;

    auto* buffer = swap_buffers[swap_chain->GetCurrentBackBufferIndex()].Get();
    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = buffer;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
    commands->ResourceBarrier(1, &barrier);

    D3D12_TEXTURE_COPY_LOCATION source = {};
    source.pResource = upload.Get();
    source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    source.PlacedFootprint = upload_layout;

    D3D12_TEXTURE_COPY_LOCATION target = {};
    target.pResource = buffer;
    target.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    commands->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);

    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    commands->ResourceBarrier(1, &barrier);
    if (!Check(commands->Close(), "Close frame command list"))
        return false;

    ID3D12CommandList* submitted[] = {commands.Get()};
    queue->ExecuteCommandLists(1, submitted);
    const HRESULT present_result = swap_chain->Present(1, 0);
    const bool copy_complete = WaitForCopy();
    return Check(present_result, "Present") && copy_complete;
}

void ShutdownFrameOutput()
{
    if (upload_pixels) {
        upload->Unmap(0, nullptr);
        upload_pixels = nullptr;
    }
    if (fence_event)
        CloseHandle(fence_event);
    if (previous_bitmap)
        SelectObject(bitmap_dc, previous_bitmap);
    if (bitmap)
        DeleteObject(bitmap);
    if (bitmap_dc)
        DeleteDC(bitmap_dc);
}
