#include "SelectionFixture.h"
#include "SceneSelection_p.h"
#include <QApplication>
#include <cstdio>
using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main(int argc,char** argv)
{
    QApplication app(argc,argv);
    SceneModel scene;
    CHECK(scene.insertBatch(SelectionFixture::objects()));
    const auto hit = [&](int x,int y) {
        QString result;
        float nearest=1;
        for (const auto& b : SelectionFixture::boxes)
            if (scene.visible(b.id) && b.depth<nearest && b.pixels.contains(QPointF(x,y))) {
                nearest=b.depth;
                result=b.id;
            }
        return result;
    };
    // Reference sets only. Interactive drag selection is a separate feature.
    const auto rectangle = [](int left,int top,int right,int bottom,bool crossing) {
        QStringList ids;
        for (const auto& box : SelectionFixture::boxes) {
            const auto& r=box.pixels;
            const bool touches=r.left()<=right && r.right()>=left && r.top()<=bottom && r.bottom()>=top;
            const bool inside=r.left()>=left && r.right()<=right && r.top()>=top && r.bottom()<=bottom;
            if (crossing ? touches : inside) ids.append(box.id);
        }
        return ids.join(',');
    };
    CHECK(rectangle(90,90,310,170,false)=="A,B,E");
    CHECK(rectangle(90,90,310,170,true)=="A,B,C,D,E");
    CHECK(rectangle(290,95,300,165,true)=="C");
    CHECK(hit(230,120)=="E" && hit(130,150)=="A");
    CHECK(scene.setLayerVisible(SceneLayer::Buildings,false) && hit(230,120)=="B");
    CHECK(scene.setLayerVisible(SceneLayer::Buildings,true));
    CHECK(selectHit(scene,hit(120,120),Qt::NoModifier));
    int signalsSeen=0;
    QObject::connect(&scene,&SceneModel::changed,[&]{++signalsSeen;});
    CHECK(selectHit(scene,hit(210,120),Qt::ShiftModifier));
    CHECK(scene.selectedIds()==QStringList({"A","B"}) && signalsSeen==1);
    CHECK(selectHit(scene,"B",Qt::ShiftModifier) && signalsSeen==1);
    CHECK(!applySelection(scene,{"A","missing"},SelectionOp::Toggle) && signalsSeen==1);
    CHECK(selectHit(scene,hit(700,500),Qt::ControlModifier) && signalsSeen==1);
    CHECK(selectHit(scene,"A",Qt::ControlModifier) && scene.selectedId()=="B");
    CHECK(applySelection(scene,{"A","C","A"},SelectionOp::Toggle));
    CHECK(scene.selectedIds()==QStringList({"B","A","C"}));
    CHECK(selectHit(scene,"A",Qt::ControlModifier|Qt::ShiftModifier));
    CHECK(scene.selectedIds()==QStringList({"B","C"}));
    QTreeWidget tree;
    QHash<QString,QTreeWidgetItem*> items;
    for (const auto& id : scene.objects().keys()) items.insert(id,new QTreeWidgetItem(&tree,{id}));
    int echoes=0;
    QObject::connect(&tree,&QTreeWidget::itemSelectionChanged,[&]{++echoes;});
    ZKGuiSelection::mirror(tree,items,scene.selectedIds());
    CHECK(tree.currentItem()==items["B"] && tree.selectedItems().size()==2 && !echoes);
    CHECK(scene.remove("B") && scene.selectedId()=="C");
    ZKGuiSelection::mirror(tree,items,scene.selectedIds());
    CHECK(tree.currentItem()==items["C"] && tree.selectedItems().size()==1);
    CHECK(selectHit(scene,{},Qt::NoModifier) && scene.selectedIds().isEmpty());
    ZKGuiSelection::mirror(tree,items,scene.selectedIds());
    CHECK(tree.selectedItems().isEmpty() && !echoes);
    for (auto it=items.begin();it!=items.end();++it) it.value()->setData(0,Qt::UserRole,it.key());
    ZKGuiSelection::bind(&tree,&scene,items,Qt::UserRole);
    tree.show();
    app.processEvents();
    auto click = [&](const QString& id,Qt::KeyboardModifiers mods) {
        const QPointF pt=tree.visualItemRect(items[id]).center();
        for (auto type : {QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
            const bool down=type==QEvent::MouseButtonPress;
            QMouseEvent event(type,pt,tree.viewport()->mapToGlobal(pt.toPoint()),Qt::LeftButton,
                              down ? Qt::LeftButton : Qt::NoButton,down ? mods : Qt::NoModifier);
            app.sendEvent(tree.viewport(),&event);
        }
    };
    click("A",Qt::NoModifier);
    click("D",Qt::ShiftModifier);
    CHECK(scene.selectedIds()==QStringList({"A","D"}) && tree.selectedItems().size()==2);
    click("A",Qt::ControlModifier);
    CHECK(scene.selectedId()=="D" && tree.currentItem()==items["D"]);
    click("D",Qt::ControlModifier|Qt::ShiftModifier);
    CHECK(scene.selectedIds().isEmpty() && tree.selectedItems().isEmpty());
    std::puts("tree mouse gestures: replace, add, toggle, remove passed");
    return 0;
}
