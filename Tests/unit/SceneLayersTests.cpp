#include "SceneLayers_p.h"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); return 1; } } while (false)

struct FindGroup : vsg::Visitor
{
    explicit FindGroup(vsg::Group* target) : target(target) {}
    void apply(vsg::Group& group) override
    {
        if (&group == target) found = true;
        group.traverse(*this);
    }
    vsg::Group* target;
    bool found = false;
};

int main()
{
    using namespace ZKRender;
    SceneLayers a, b;
    const auto root = a.root();
    CHECK(root != b.root());
    CHECK(root->children.size() == static_cast<std::size_t>(SceneLayer::Count));
    auto first = vsg::Group::create();
    auto next = vsg::Group::create();
    for (int i = 0; i < static_cast<int>(SceneLayer::Count); ++i) {
        const auto layer = static_cast<SceneLayer>(i);
        CHECK(a.visible(layer) && !a.content(layer));
        CHECK(a.replace(layer, first));
        CHECK(first->referenceCount() == 2);
        CHECK(a.setVisible(layer, false));
        CHECK(a.replace(layer, next));
        CHECK(first->referenceCount() == 1);
        CHECK(a.content(layer) == next.get() && !a.visible(layer));
        CHECK(!b.content(layer) && b.visible(layer));
        CHECK(a.replace(layer, {}));
        CHECK(!a.content(layer) && next->referenceCount() == 1);
        CHECK(a.setVisible(layer, true));
    }
    CHECK(a.root() == root);
    CHECK(!a.replace(SceneLayer::Terrain, root));
    CHECK(!a.replace(SceneLayer::Count, first));
    CHECK(!a.setVisible(static_cast<SceneLayer>(-1), false));
    CHECK(a.replace(SceneLayer::Buildings, first));
    CHECK(a.replace(SceneLayer::Equipment, next));
    CHECK(a.setVisible(SceneLayer::Buildings, false));
    CHECK(a.visible(SceneLayer::Equipment) && a.content(SceneLayer::Equipment) == next.get());
    FindGroup hidden(first.get()), shown(next.get());
    root->traverse(hidden);
    root->traverse(shown);
    CHECK(!hidden.found && shown.found);
    return 0;
}
