#include "Mesh.h"
#include <cmath>

// Конструктор по умолчанию
Mesh::Mesh() : color(Color::White()) {}

// Конструктор с массивом вершин и индексов
Mesh::Mesh(const std::vector<Vertex> &vertices, const std::vector<int> &indices)
    : vertices(vertices), indices(indices), color(Color::White()) {}

// Добавление вершины
void Mesh::addVertex(const Vertex &vertex)
{
    vertices.push_back(vertex);
}

// Добавление индекса
void Mesh::addIndex(int index)
{
    indices.push_back(index);
}

// Получение вершины по индексу
Vertex Mesh::getVertex(int index) const
{
    if (index >= 0 && size_t(index) < vertices.size())
    {
        return vertices[index];
    }
    return Vertex(); // Возврат пустой вершины, если индекс вне диапазона
}

// Применение трансформации к мешу
void Mesh::applyTransformation(const Matrix4 &matrix)
{
    for (auto &vertex : vertices)
    {
        Vector3 transformedPosition = matrix.multiply(vertex.position);
        vertex.position = transformedPosition;
    }
}

// Получение количества вершин
int Mesh::getVertexCount() const
{
    return vertices.size();
}

// Получение количества индексов
int Mesh::getIndexCount() const
{
    return indices.size();
}

// Получение цвета
Color Mesh::getColor() const
{
    return color;
}

Mesh Mesh::createPlane(float width, float depth)
{
    Mesh plane;

    // Вершины
    float halfWidth = width / 2;
    float halfDepth = depth / 2;
    plane.vertices = {
        Vertex({-halfWidth, 0.0f, -halfDepth}, {0.0f, 0.0f}),
        Vertex({halfWidth, 0.0f, -halfDepth}, {0.0f, 0.0f}),
        Vertex({halfWidth, 0.0f, halfDepth}, {0.0f, 0.0f}),
        Vertex({-halfWidth, 0.0f, halfDepth}, {0.0f, 0.0f}),
    };

    // Индексы
    plane.indices = {
        0, 2, 1,
        0, 3, 2};

    return plane;
}

// Создание куба
Mesh Mesh::createCube(int sideLength)
{
    Mesh cube;
    float halfSide = sideLength * 0.5f;

    cube.vertices = {
        Vertex({-halfSide, -halfSide, -halfSide}, {0.0f, 0.0f}),
        Vertex({halfSide, -halfSide, -halfSide}, {0.0f, 0.0f}),
        Vertex({halfSide, halfSide, -halfSide}, {0.0f, 0.0f}),
        Vertex({-halfSide, halfSide, -halfSide}, {0.0f, 0.0f}),
        Vertex({-halfSide, -halfSide, halfSide}, {0.0f, 0.0f}),
        Vertex({halfSide, -halfSide, halfSide}, {0.0f, 0.0f}),
        Vertex({halfSide, halfSide, halfSide}, {0.0f, 0.0f}),
        Vertex({-halfSide, halfSide, halfSide}, {0.0f, 0.0f})};

    cube.indices = {
        0, 2, 1, 2, 0, 3, // Задняя грань
        4, 5, 6, 6, 7, 4, // Передняя грань
        0, 4, 7, 7, 3, 0, // Левая грань
        1, 6, 5, 6, 1, 2, // Правая грань
        0, 1, 5, 5, 4, 0, // Нижняя грань
        3, 6, 2, 6, 3, 7  // Верхняя грань
    };

    return cube;
}

Mesh Mesh::createSphere(float radius, int sectors)
{
    Mesh sphere;
    if (sectors < 3 || sectors > 31 || !(radius > 0)) return sphere;
    constexpr float pi=3.14159265358979323846f;
    sphere.vertices.reserve(2+size_t(sectors-1)*sectors);
    sphere.indices.reserve(size_t(6)*sectors*(sectors-1));
    sphere.vertices.emplace_back(Vector3(0.f,radius,0.f),Vector2());
    for(int i=1;i<sectors;i++) {
        const float phi=i*pi/sectors, radial=radius*std::sin(phi), y=radius*std::cos(phi);
        for(int j=0;j<sectors;j++) {
            const float theta=j*2*pi/sectors;
            sphere.vertices.emplace_back(Vector3(radial*std::cos(theta),y,radial*std::sin(theta)),Vector2());
        }
    }
    const int south=int(sphere.vertices.size());
    sphere.vertices.emplace_back(Vector3(0.f,-radius,0.f),Vector2());
    for(int j=0;j<sectors;j++) {
        const int next=(j+1)%sectors;
        sphere.indices.insert(sphere.indices.end(),{0,1+next,1+j});
        for(int i=0;i<sectors-2;i++){
            const int a=1+i*sectors+j,b=1+i*sectors+next,c=a+sectors,d=b+sectors;
            sphere.indices.insert(sphere.indices.end(),{a,b,c,c,b,d});
        }
        const int base=1+(sectors-2)*sectors;
        sphere.indices.insert(sphere.indices.end(),{base+j,base+next,south});
    }
    return sphere;
}

Mesh Mesh::createPyramid(float baseLength, float height)
{
    Mesh pyramid;

    // Вершины
    float halfBase = baseLength / 2;
    pyramid.vertices = {
        Vertex({0.0f, height, 0.0f}, {0.0f, 0.0f}),            // Вершина
        Vertex({-halfBase, 0.0f, -halfBase}, {0.0f, 0.0f}), // Задний левый угол
        Vertex({halfBase, 0.0f, -halfBase}, {0.0f, 0.0f}),  // Задний правый угол
        Vertex({halfBase, 0.0f, halfBase}, {0.0f, 0.0f}),   // Передний правый угол
        Vertex({-halfBase, 0.0f, halfBase}, {0.0f, 0.0f})   // Передний левый угол
    };

    // Индексы
    pyramid.indices = {
        0, 2, 1,         // Задняя грань
        0, 3, 2,         // Правая грань
        0, 4, 3,         // Передняя грань
        0, 1, 4,         // Левая грань
        1, 2, 3, 3, 4, 1 // Основание
    };

    return pyramid;
}

Mesh Mesh::createCone(float radius, float height, int sectors)
{
    Mesh cone;
    if (sectors < 3 || sectors > 64 || !(radius > 0)) return cone;
    cone.vertices.reserve(sectors+2);
    cone.indices.reserve(sectors*3);

    // Вершина конуса
    cone.vertices.push_back(Vertex({0.0f, height, 0.0f}, {0.0f, 0.0f}));

    // Вершины основания
    for (int i = 0; i < sectors; ++i)
    {
        float theta = i * 6.2831853071795864769f / sectors;
        float x = radius * cosf(theta);
        float z = radius * sinf(theta);
        cone.vertices.push_back(Vertex({x, 0.0f, z}, {0.0f, 0.0f}));
    }

    // Индексы
    for (int i = 1; i <= sectors; ++i)
    {
        cone.indices.push_back(0);               // Вершина
        cone.indices.push_back(i % sectors + 1); // Следующая вершина
        cone.indices.push_back(i);               // Текущая вершина
    }

    return cone;
}
