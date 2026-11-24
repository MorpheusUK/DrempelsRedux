// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#include "presenter.h"
#include <cstring>
#include <d3dcompiler.h>

bool Presenter::initialize(HWND window, bool forceGdi) {
    window_ = window;
    gpu_ = false;
    target_.Reset();
    texture_.Reset();
    view_.Reset();
    swap_.Reset();
    sampler_.Reset();
    vs_.Reset();
    ps_.Reset();
    context_.Reset();
    device_.Reset();
    outputW_ = outputH_ = textureW_ = textureH_ = 0;
    if (forceGdi)
        return true;
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.OutputWindow = window;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    D3D_FEATURE_LEVEL level;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                               D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                               D3D11_SDK_VERSION, &desc, &swap_, &device_, &level, &context_);
    if (FAILED(hr))
        return true; // GDI fallback avoids a software D3D device's additional cost.
    const char *shader = R"(
        Texture2D source:register(t0); SamplerState linearSampler:register(s0);
        struct Output { float4 position:SV_POSITION; float2 uv:TEXCOORD0; };
        Output VS(uint id:SV_VertexID) {
            Output o; float2 uv=float2((id<<1)&2,id&2);
            o.uv=uv; o.position=float4(uv*float2(2,-2)+float2(-1,1),0,1); return o;
        }
        float4 PS(Output input):SV_TARGET { return float4(source.Sample(linearSampler,input.uv).rgb,1); }
    )";
    Ptr<ID3DBlob> vertex, pixel, error;
    if (FAILED(D3DCompile(shader, strlen(shader), nullptr, nullptr, nullptr, "VS", "vs_4_0",
                          D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vertex, &error)) ||
        FAILED(D3DCompile(shader, strlen(shader), nullptr, nullptr, nullptr, "PS", "ps_4_0",
                          D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pixel, &error)))
        return true;
    if (FAILED(device_->CreateVertexShader(vertex->GetBufferPointer(), vertex->GetBufferSize(), nullptr,
                                           &vs_)) ||
        FAILED(device_->CreatePixelShader(pixel->GetBufferPointer(), pixel->GetBufferSize(), nullptr, &ps_)))
        return true;
    D3D11_SAMPLER_DESC sample{};
    sample.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sample.AddressU = sample.AddressV = sample.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sample.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device_->CreateSamplerState(&sample, &sampler_)))
        return true;
    gpu_ = true;
    return true;
}
void Presenter::paintGdi(HDC dc, const drempels::Engine &engine) {
    RECT rect;
    GetClientRect(window_, &rect);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = engine.width();
    info.bmiHeader.biHeight = -engine.height();
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchDIBits(dc, 0, 0, rect.right, rect.bottom, 0, 0, engine.width(), engine.height(),
                  engine.pixels().data(), &info, DIB_RGB_COLORS, SRCCOPY);
}
bool Presenter::present(const drempels::Engine &engine) {
    if (!gpu_) {
        HDC dc = GetDC(window_);
        if (dc) {
            paintGdi(dc, engine);
            ReleaseDC(window_, dc);
        }
        return true;
    }
    RECT rect;
    GetClientRect(window_, &rect);
    UINT w = UINT(rect.right), h = UINT(rect.bottom);
    if (!w || !h)
        return true;
    auto fallback = [&] {
        initialize(window_, true);
        return false;
    };
    if (w != outputW_ || h != outputH_) {
        context_->OMSetRenderTargets(0, nullptr, nullptr);
        target_.Reset();
        if (FAILED(swap_->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0)))
            return fallback();
        Ptr<ID3D11Texture2D> back;
        if (FAILED(swap_->GetBuffer(0, IID_PPV_ARGS(&back))) ||
            FAILED(device_->CreateRenderTargetView(back.Get(), nullptr, &target_)))
            return fallback();
        outputW_ = w;
        outputH_ = h;
    }
    if (UINT(engine.width()) != textureW_ || UINT(engine.height()) != textureH_) {
        texture_.Reset();
        view_.Reset();
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = engine.width();
        desc.Height = engine.height();
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(device_->CreateTexture2D(&desc, nullptr, &texture_)) ||
            FAILED(device_->CreateShaderResourceView(texture_.Get(), nullptr, &view_)))
            return fallback();
        textureW_ = engine.width();
        textureH_ = engine.height();
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context_->Map(texture_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
        return fallback();
    for (UINT y = 0; y < textureH_; y++)
        std::memcpy(static_cast<char *>(mapped.pData) + size_t(y) * mapped.RowPitch,
                    engine.pixels().data() + size_t(y) * textureW_, size_t(textureW_) * 4);
    context_->Unmap(texture_.Get(), 0);
    D3D11_VIEWPORT vp{0, 0, float(w), float(h), 0, 1};
    context_->RSSetViewports(1, &vp);
    auto target = target_.Get();
    context_->OMSetRenderTargets(1, &target, nullptr);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vs_.Get(), nullptr, 0);
    context_->PSSetShader(ps_.Get(), nullptr, 0);
    auto view = view_.Get();
    auto sampler = sampler_.Get();
    context_->PSSetShaderResources(0, 1, &view);
    context_->PSSetSamplers(0, 1, &sampler);
    context_->Draw(3, 0);
    HRESULT hr = swap_->Present(1, 0);
    if (FAILED(hr))
        return fallback();
    return true;
}
