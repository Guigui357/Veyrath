#pragma once
#include <algorithm>
#include <array>
#include <cmath>

struct Vec3 {
    float x, y, z;
    Vec3 operator+(Vec3 b) const { return {x+b.x, y+b.y, z+b.z}; }
    Vec3 operator*(float k) const { return {x*k, y*k, z*k}; }
    float dot(Vec3 b) const { return x*b.x + y*b.y + z*b.z; }
};

struct Camera {
    Vec3 eye{71.5f, 10.6f, 95.1f};
    float yaw = 0.f, pitch = -.322f;

    Vec3 right() const { return {std::cos(yaw), 0, std::sin(yaw)}; }
    Vec3 front() const {
        return {std::sin(yaw)*std::cos(pitch), std::sin(pitch),
                -std::cos(yaw)*std::cos(pitch)};
    }

    Vec3 heading() const { return {std::sin(yaw),0,-std::cos(yaw)}; }
    void turn(float dx,float dy) {
        yaw=std::remainder(yaw+dx,6.28318530718f);
        pitch=std::clamp(pitch+dy,-1.55f,1.55f);
    }

    // Projeção * visão em ordem de colunas, com 60 graus no eixo menor.
    std::array<float, 16> matrix(float aspect) const {
        const Vec3 f = front(), r = right();
        const Vec3 u{-r.z*f.y, std::cos(pitch), r.x*f.y};
        const Vec3 x = r*(1.7320508f / std::max(aspect, 1.f));
        const Vec3 y = u*(1.7320508f * std::min(aspect, 1.f));
        constexpr float n = 0.05f, farZ = 112.f;
        const Vec3 z = f*((farZ+n)/(farZ-n));
        return {x.x, y.x, z.x, f.x,
                x.y, y.y, z.y, f.y,
                x.z, y.z, z.z, f.z,
                -x.dot(eye), -y.dot(eye), -z.dot(eye)-2*n*farZ/(farZ-n), -f.dot(eye)};
    }
};
