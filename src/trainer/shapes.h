// Draws the simple shapes of utility.h in the world: smokes that hide what is behind them, walls, areas on the floor and small marks. They are drawn from
// numbers, with no image or model.
#pragma once
#include "engine/render/ball_paint.h"
#include "engine/render/renderer.h"
#include "trainer/utility.h"
#include <memory>
#include <span>

namespace trainer {

class Shapes {
public:
    // now: seconds, for what moves by itself. Everything goes over what is already drawn, with its depth.
    void draw(Renderer& v, const Camera& cam, std::span<const Prop> props, const Vec3& sun, float exposure, float now);
    // The walls and floors as bare shapes, for the tests: their made-up map has nothing to look at.
    void drawBare(Renderer& v, const Camera& cam, const World& world, const Vec3& sun, float exposure);
    const std::string& error() const { return error_; }
private:
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    struct Vertex { Vec3 at, normal; float color[4]; float kind; };  // kind: 0 lit, 1 a smoke, 2 by its own light
    bool init(Renderer& v);
    void build(const Prop& p, std::vector<Vertex>& to) const;
    void done(Renderer& v);
    bool tell(Renderer& v, const Camera& cam, const Vec3& sun, float exposure, float now);
    void pass(Renderer& v, const std::vector<Vertex>& all, bool solid);
    std::vector<Vertex> solid_, clear_, bare_;
    std::vector<Vec3> ball_;  // of radius 1, three by three
    P<ID3D11VertexShader> vs_;
    P<ID3D11PixelShader> ps_;
    P<ID3D11InputLayout> il_;
    P<ID3D11Buffer> cb_, vb_;
    size_t fits_ = 0;
    P<ID3D11BlendState> bl_;
    P<ID3D11DepthStencilState> dsSolid_, dsClear_;
    P<ID3D11RasterizerState> rs_;
    std::unique_ptr<BallPaint> fog_;
    std::string error_;
    bool tried_ = false;
};

}
