// SPDX-License-Identifier: GPL-3.0-only
// Drempels Redux v2.0 — modified 2026-11-24.
// Modifications copyright (c) 2026 MorpheusUK.
// All rights reserved, subject to the GNU GPL version 3.
// Original Drempels copyright (c) 2000-2005 Ryan M. Geiss.
// See COPYING and LICENSE.md; third-party notices remain unchanged.

#pragma once
#include "engine.h"
#include <d3d11.h>
#include <dxgi.h>
#include <windows.h>
#include <wrl/client.h>

class Presenter {
  public:
    bool initialize(HWND window, bool forceGdi = false);
    bool present(const drempels::Engine &engine);
    void paintGdi(HDC dc, const drempels::Engine &engine);
    bool usesGpu() const { return gpu_; }

  private:
    template <class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    HWND window_ = nullptr;
    bool gpu_ = false;
    UINT outputW_ = 0, outputH_ = 0, textureW_ = 0, textureH_ = 0;
    Ptr<ID3D11Device> device_;
    Ptr<ID3D11DeviceContext> context_;
    Ptr<IDXGISwapChain> swap_;
    Ptr<ID3D11RenderTargetView> target_;
    Ptr<ID3D11Texture2D> texture_;
    Ptr<ID3D11ShaderResourceView> view_;
    Ptr<ID3D11VertexShader> vs_;
    Ptr<ID3D11PixelShader> ps_;
    Ptr<ID3D11SamplerState> sampler_;
};
