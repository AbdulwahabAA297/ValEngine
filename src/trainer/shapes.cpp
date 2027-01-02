#include "trainer/shapes.h"
#include "engine/render/shader.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <d3dcompiler.h>

namespace trainer {

namespace {
    constexpr char kShapes[] = R"(
cbuffer C : register(b0) {
    row_major float4x4 vp;
    float4 eye;  // w: exposure
    float4 sun;  // w: seconds
};
struct V {
    float4 p : SV_Position;
    float3 at : A;
    float3 n : N;
    float4 c : C;
    float kind : K;
};
V vs(float3 p : P, float3 n : N, float4 c : C, float kind : K) {
    V o;
    o.p = mul(vp, float4(p, 1));
    o.at = p;
    o.n = n;
    o.c = c;
    o.kind = kind;
    return o;
}
float cell(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
float noise(float3 p) {
    float3 i = floor(p), f = frac(p);
    f = f * f * (3 - 2 * f);
    float4 a = float4(cell(i), cell(i + float3(1, 0, 0)), cell(i + float3(0, 1, 0)), cell(i + float3(1, 1, 0)));
    i.z += 1;
    float4 b = float4(cell(i), cell(i + float3(1, 0, 0)), cell(i + float3(0, 1, 0)), cell(i + float3(1, 1, 0)));
    float4 q = lerp(a, b, f.z);
    return lerp(lerp(q.x, q.y, f.x), lerp(q.z, q.w, f.x), f.y);
}
float4 ps(V i) : SV_Target {
    float3 n = normalize(i.n), to = normalize(eye.xyz - i.at);
    float3 c = i.c.rgb;
    if (i.kind < .5) {
        if (dot(n, to) < 0) n = -n;
        c *= .42 + .2 * n.z + .45 * saturate(dot(n, sun.xyz));
    } else if (i.kind < 1.5) {
        float3 q = i.at * .011 + float3(0, 0, -sun.w * .12);
        float t = noise(q) * .6 + noise(q * 2.3 + sun.w * .07) * .28 + noise(q * 5.1) * .12;
        float rim = 1 - saturate(dot(n, to));
        c = c * (.55 + .32 * t + .16 * n.z) + rim * rim * .1;
    }
    return float4(c / eye.w, i.c.a);
}
)";

    struct Constants { float vp[16], eye[4], sun[4]; };

    // from the color of a screen to the one of the light
    float linear(unsigned c, int shift) { return std::pow(float(c >> shift & 255) / 255, 2.2f); }

    // what somebody inside a smoke sees: a little around, and nothing farther
    BallPaint::Sight insideOf(unsigned color) {
        const float r = linear(color, 16) * .55f, g = linear(color, 8) * .55f, b = linear(color, 0) * .55f;
        return {120, 90, 420, 160, {r, g, b}, {r * .8f, g * .8f, b * .8f}};
    }
}

bool Shapes::init(Renderer& v) {
    if (std::exchange(tried_, true)) return vs_ != nullptr;
    constexpr int kAround = 28, kUp = 16;
    const auto point = [](int a, int u) {
        const float yaw = float(a) * 6.2831853f / kAround, pitch = (float(u) / kUp - .5f) * 3.14159265f;
        return Vec3{std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
    };
    for (int u = 0; u < kUp; u++)
        for (int a = 0; a < kAround; a++) {
            const Vec3 p = point(a, u), q = point(a + 1, u), r = point(a + 1, u + 1), s = point(a, u + 1);
            ball_.insert(ball_.end(), {p, q, r, p, r, s});
        }
    ID3D11Device* d = v.dev();
    P<ID3DBlob> a, b, e;
    const auto right = [&](HRESULT hr) {
        if (FAILED(hr) && error_.empty()) error_ = e ? static_cast<const char*>(e->GetBufferPointer()) : "Direct3D refused the simple shapes";
        return SUCCEEDED(hr);
    };
    const D3D11_INPUT_ELEMENT_DESC in[]{{"P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, at), D3D11_INPUT_PER_VERTEX_DATA, 0}, {"N", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, normal), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"C", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, color), D3D11_INPUT_PER_VERTEX_DATA, 0}, {"K", 0, DXGI_FORMAT_R32_FLOAT, 0, offsetof(Vertex, kind), D3D11_INPUT_PER_VERTEX_DATA, 0}};
    const CD3D11_BUFFER_DESC bc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    CD3D11_DEPTH_STENCIL_DESC zd(D3D11_DEFAULT);
    zd.DepthFunc = D3D11_COMPARISON_GREATER;
    CD3D11_DEPTH_STENCIL_DESC zc = zd;
    zc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    CD3D11_RASTERIZER_DESC rd(D3D11_DEFAULT);
    rd.CullMode = D3D11_CULL_NONE;
    CD3D11_BLEND_DESC bd(D3D11_DEFAULT);
    auto& t = bd.RenderTarget[0];
    t.BlendEnable = TRUE;
    t.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    t.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    t.SrcBlendAlpha = D3D11_BLEND_ZERO;
    t.DestBlendAlpha = D3D11_BLEND_ONE;
    P<ID3D11VertexShader> made;
    if (!right(compileShader(kShapes, sizeof kShapes - 1, "vs", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &a, &e)) || !right(compileShader(kShapes, sizeof kShapes - 1, "ps", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, &b, &e))) return false;
    e.Reset();
    if (!right(d->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), nullptr, &made)) || !right(d->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &ps_))
        || !right(d->CreateInputLayout(in, UINT(std::size(in)), a->GetBufferPointer(), a->GetBufferSize(), &il_)) || !right(d->CreateBuffer(&bc, nullptr, &cb_)) || !right(d->CreateDepthStencilState(&zd, &dsSolid_))
        || !right(d->CreateDepthStencilState(&zc, &dsClear_)) || !right(d->CreateRasterizerState(&rd, &rs_)) || !right(d->CreateBlendState(&bd, &bl_)))
        return false;
    try { fog_ = std::make_unique<BallPaint>(d); } catch (const std::exception& x) { return error_ = x.what(), false; }
    vs_ = made;
    return true;
}

void Shapes::build(const Prop& p, std::vector<Vertex>& to) const {
    const float r = linear(p.color, 16), g = linear(p.color, 8), b = linear(p.color, 0), kind = p.shape == Prop::Cloud ? 1.f : p.glows ? 2.f : 0.f, bright = p.glows ? 1.25f : 1;
    const auto add = [&](const Vec3& at, const Vec3& n) { to.push_back({at, n, {r * bright, g * bright, b * bright, p.alpha}, kind}); };
    switch (p.shape) {
    case Prop::Cloud:
    case Prop::Ball:
        for (const Vec3& q : ball_) add(p.at + q * p.radius, q);
        break;
    case Prop::Disc:
    case Prop::Ring: {
        constexpr int kSides = 48;
        const float in = p.shape == Prop::Disc ? 0 : std::max(0.f, p.radius - p.deep);
        for (int k = 0; k < kSides; k++) {
            const float a = float(k) * 6.2831853f / kSides, c = float(k + 1) * 6.2831853f / kSides;
            const Vec3 x{std::cos(a), std::sin(a), 0}, y{std::cos(c), std::sin(c), 0}, up{0, 0, 1};
            for (const Vec3& q : {x * in, x * p.radius, y * p.radius}) add(p.at + q, up);
            if (in > 0) for (const Vec3& q : {x * in, y * p.radius, y * in}) add(p.at + q, up);
        }
        break;
    }
    case Prop::Box: {
        const Vec3 x{std::cos(p.yaw) * p.wide / 2, std::sin(p.yaw) * p.wide / 2, 0}, y{-std::sin(p.yaw) * p.deep / 2, std::cos(p.yaw) * p.deep / 2, 0}, z{0, 0, p.tall};
        const auto face = [&](const Vec3& c, const Vec3& u, const Vec3& w) {
            Vec3 n = cross(u, w);
            n = n * (1 / std::max(1e-6f, std::sqrt(dot(n, n))));
            for (const Vec3& q : {c - u - w, c + u - w, c + u + w, c - u - w, c + u + w, c - u + w}) add(q, n);
        };
        const Vec3 half = z * .5f, middle = p.at + half;
        face(middle + x, y, half), face(middle - x, y, half), face(middle + y, x, half), face(middle - y, x, half), face(p.at + z, x, y), face(p.at, x, y);
        break;
    }
    }
}

void Shapes::pass(Renderer& v, const std::vector<Vertex>& all, bool solid) {
    if (all.empty()) return;
    ID3D11DeviceContext* x = v.ctx();
    if (fits_ < all.size()) {
        fits_ = all.size() + all.size() / 2;
        const CD3D11_BUFFER_DESC d(UINT(fits_ * sizeof(Vertex)), D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
        vb_.Reset();
        if (FAILED(v.dev()->CreateBuffer(&d, nullptr, &vb_))) {
            fits_ = 0;
            return;
        }
    }
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(x->Map(vb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    std::memcpy(m.pData, all.data(), all.size() * sizeof(Vertex));
    x->Unmap(vb_.Get(), 0);
    const UINT stride = sizeof(Vertex), zero = 0;
    x->IASetInputLayout(il_.Get());
    x->IASetVertexBuffers(0, 1, vb_.GetAddressOf(), &stride, &zero);
    x->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    x->VSSetShader(vs_.Get(), nullptr, 0);
    x->PSSetShader(ps_.Get(), nullptr, 0);
    x->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    x->RSSetState(rs_.Get());
    x->OMSetDepthStencilState(solid ? dsSolid_.Get() : dsClear_.Get(), 0);
    x->OMSetBlendState(solid ? nullptr : bl_.Get(), nullptr, ~0u);
    x->Draw(UINT(all.size()), 0);
}

void Shapes::draw(Renderer& v, const Camera& cam, std::span<const Prop> props, const Vec3& sun, float exposure, float now) {
    if (props.empty() || !init(v)) return;
    const Prop* inside = nullptr;
    solid_.clear();
    clear_.clear();
    for (const Prop& p : props) {
        if (p.shape == Prop::Cloud) {
            const Vec3 d = p.at - cam.eye;
            if (dot(d, d) < p.radius * p.radius) {
                inside = &p;
                continue;
            }
        }
        build(p, p.alpha >= 1 ? solid_ : clear_);
    }
    if (!tell(v, cam, sun, exposure, now)) return;
    pass(v, solid_, true);
    pass(v, clear_, false);
    if (inside) {
        BallPaint::Sight s = insideOf(inside->color);
        for (float* q : {s.color, s.deep})
            for (int k = 0; k < 3; k++) q[k] /= std::max(1e-3f, exposure);
        fog_->draw(v, cam, s);
    }
    done(v);
}

void Shapes::drawBare(Renderer& v, const Camera& cam, const World& world, const Vec3& sun, float exposure) {
    if (!init(v) || !tell(v, cam, sun, exposure, 0)) return;
    if (bare_.size() != world.triangles() * 3) {
        bare_.clear();
        world.each([&](const Vec3& a, const Vec3& b, const Vec3& c, int) {
            Vec3 n = cross(b - a, c - a);
            n = n * (1 / std::max(1e-6f, std::sqrt(dot(n, n))));
            const bool floor = std::fabs(n.z) > .7f;
            for (const Vec3& p : {a, b, c}) bare_.push_back({p, n, {floor ? .30f : .42f, floor ? .31f : .40f, floor ? .33f : .36f, 1}, 0});
        });
    }
    pass(v, bare_, true);
    done(v);
}

void Shapes::done(Renderer& v) {
    ID3D11DeviceContext* x = v.ctx();
    x->OMSetBlendState(nullptr, nullptr, ~0u);
    x->OMSetDepthStencilState(nullptr, 0);
    x->RSSetState(nullptr);
    x->IASetInputLayout(nullptr);
}

bool Shapes::tell(Renderer& v, const Camera& cam, const Vec3& sun, float exposure, float now) {
    ID3D11DeviceContext* x = v.ctx();
    Constants c{};
    cameraMatrix(cam, v.aspect(), c.vp);
    std::memcpy(c.eye, &cam.eye, 12);
    c.eye[3] = std::max(1e-3f, exposure);
    std::memcpy(c.sun, &sun, 12);
    c.sun[3] = now;
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(x->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return false;
    std::memcpy(m.pData, &c, sizeof c);
    x->Unmap(cb_.Get(), 0);
    return true;
}

}
