#include "DragOutline_p.h"
#include "../performance/HighlightProbe.h"
#include "SelectionFixture.h"
#include "RectangleSelection_p.h"
#include "SceneSelection_p.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QStyledItemDelegate>
#include <cstdio>
using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main(int argc,char** argv)
{
    QApplication app(argc,argv);
    {
        QImage pixels(100,100,QImage::Format_RGB32);
        pixels.fill(QColor(113,195,221));
        CHECK(Benchmark::yellowPixels(pixels)==0);
        for (int i=0;i<3493;++i) pixels.setPixelColor(i%100,i/100,QColor(255,191,12));
        CHECK(Benchmark::yellowPixels(pixels)==3493);
        Benchmark::SampleWindow samples;
        auto positive=[](int n){ return n>0; };
        for (int i=0;i<97;++i) samples.append(0);
        CHECK(!samples.accepts(positive));
        samples.append(3493);
        samples.append(3494);
        CHECK(!samples.accepts(positive));
        samples.append(3492);
        CHECK(samples.accepts(positive) && samples.median()==3493);
        for (int i=0;i<3;++i) samples.append(0);
        CHECK(samples.accepts([](int n){return n<3493;}) && samples.median()==0);
        std::puts("desktop sample classifier: 97 zeros rejected, 0 -> 3493 -> 0 passed");
    }
    {
        QWindow host;
        host.resize(800,600);
        host.show();
        app.processEvents();
        const auto expected=qEnvironmentVariableIntValue("ZK_EXPECT_DPR_PERCENT");
        std::printf("selection logical=800x600 dpr=%.3f\n",double(host.devicePixelRatio()));
        if (expected) CHECK(qRound(host.devicePixelRatio()*100)==expected);
        DragOutline outline(&host);
        const QRect box(90,90,220,80);
        for (bool crossing:{false,true}) {
            outline.display(box,crossing,100);
            const auto pixels=outline.mask().translated(outline.position());
            CHECK(outline.requestedFormat().alphaBufferSize()==0);
            CHECK(outline.flags().testFlag(Qt::WindowTransparentForInput));
            CHECK(pixels.contains(box.topLeft()));
            CHECK(pixels.contains(box.topLeft()+QPoint(9,0))!=crossing);
            CHECK(!pixels.intersects(box.adjusted(2,2,-2,-2)));
            CHECK(pixels.contains(box.topLeft()-QPoint(0,4)));
            outline.hide();
            CHECK(!outline.isVisible());
        }
        outline.display(QRect(780,0,20,80),false,99999);
        CHECK(QRect(QPoint(),host.size()).contains(outline.geometry()));
        outline.display(QRect(0,0,2,2),false,0);
        CHECK(!outline.isVisible());
        std::puts("opaque outline, clear interior, dashed gaps, label bounds and cleanup passed");
    }
    SceneModel scene;
    CHECK(scene.insertBatch(SelectionFixture::objects()));
    const auto project=[](const QVector3D& p) {
        return ClipVertex{p.x()/400.-1.,1.-p.y()/300.,-p.z()/100.,1.};
    };
    const auto all=[](SceneLayer) {return true;};
    const auto devices=[](SceneLayer layer) {return layer==SceneLayer::Equipment;};
    const QSize viewport(800,600);
    const QRectF area(90,90,220,80);
    SelectionFilter filter;
    CHECK(rectangleHits(scene,filter,area,viewport,false,all,project).join(',')=="A,B,E");
    CHECK(rectangleHits(scene,filter,area,viewport,true,all,project).join(',')=="A,B,C,D,E");
    CHECK(rectangleHits(scene,filter,{290,95,10,70},viewport,true,all,project).join(',')=="C");
    CHECK(rectangleHits(scene,filter,area,viewport,false,devices,project).join(',')=="A,B");
    CHECK(filteredHit(scene,filter,{230,120},viewport,all,project,false)=="E");
    filter.objectType="pv.module";
    CHECK(rectangleHits(scene,filter,area,viewport,true,all,project).join(',')=="A,B,C");
    CHECK(filteredHit(scene,filter,{230,120},viewport,all,project,false)=="B");
    filter={};
    filter.layers.insert(SceneLayer::Equipment);
    CHECK(filteredHit(scene,filter,{230,120},viewport,all,project,false)=="B");
    filter.types.insert(Primitive::Cylinder);
    CHECK(rectangleHits(scene,filter,area,viewport,true,all,project).isEmpty());
    filter={};
    const SelectionVolume center({390,290,20,20},viewport);
    CHECK(center.intersects({-1,-1,.1,1},{1,-1,.1,1},{0,1,.1,1}));
    CHECK(!center.intersects({-.8,-.8,.5,1},{.1,-.8,.5,1},{-.8,.1,.5,1}));
    CHECK(center.intersects({0,0,-.2,1},{.01,0,.2,1},{0,.01,.2,1}));
    CHECK(!center.intersects({0,0,-.2,1},{.01,0,-.3,1},{0,.01,-.5,1}));
    CHECK(!center.intersects({0,0,2,1},{.01,0,2,1},{0,.01,2,1}));
    CHECK(center.contains({.04,0,1,2}) && !center.contains({.04,0,.5,1}));
    SceneObject shape;
    shape.vertices={{400,300,-50}};
    for (auto kind : {Primitive::Point,Primitive::Cylinder,Primitive::Box}) {
        shape.primitive=kind;
        shape.rotation=QQuaternion::fromAxisAndAngle(0,0,1,45);
        CHECK(center.matches(shape,false,project));
    }
    shape.size={30,2,1};
    CHECK(!center.matches(shape,false,project) && center.matches(shape,true,project));
    shape.rotation={};
    shape.primitive=Primitive::Polyline;
    shape.vertices={{50,300,-50},{750,300,-50}};
    CHECK(!center.matches(shape,false,project) && center.matches(shape,true,project));
    shape.primitive=Primitive::TriangleMesh;
    shape.vertices={{100,100,-50},{700,100,-50},{400,500,-50}};
    shape.indices={0,1,2};
    CHECK(center.matches(shape,true,project) && !center.matches(shape,false,project));
    shape.vertices={{399,298,10},{402,298,-10},{400,302,-10}};
    CHECK(center.matches(shape,true,project) && !center.matches(shape,false,project));
    std::puts("window/crossing, edge contact, five primitives, clipping and filters passed");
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
    CHECK(!scene.setSelection(scene.objects().keys()));
    CHECK(scene.setLayerVisible(SceneLayer::Buildings,true));
    CHECK(scene.setSelection(scene.objects().keys()) && scene.selectedIds().size()==5);
    CHECK(scene.select({}));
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
    QTreeWidgetItem parent;
    for (int i : {100,10,1,25,2}) {
        auto* row=new ZKGuiSelection::ObjectItem(&parent);
        row->setText(0,QString("PV %1").arg(i));
    }
    QTreeWidget sorted;
    sorted.addTopLevelItem(&parent);
    parent.sortChildren(0,Qt::AscendingOrder);
    const bool natural=parent.child(1)->text(0)=="PV 2" && parent.child(4)->text(0)=="PV 100";
    sorted.takeTopLevelItem(0);
    CHECK(natural);
    {
        QTreeWidget dense;
        QHash<QString,QTreeWidgetItem*> rows;
        QStringList ids;
        for (int i=0;i<10000;++i) {
            const auto id=QString::number(i);
            ids.append(id);
            rows.insert(id,new QTreeWidgetItem(&dense,{id}));
        }
        ids.sort();
        ids.swapItemsAt(0,1);
        ZKGuiSelection::mirror(dense,rows,ids);
        CHECK(dense.selectionModel()->selection().size()==1 && dense.selectedItems().size()==10000);
        CHECK(dense.currentItem()==rows.value("1"));
        std::puts("10000 tree rows: one range and preserved primary");
    }
    {
        const int n=app.arguments().contains("--large-tree") ? 100000 : 10000;
        // Measure the first scroll separately from model selection. A
        // single-line tree should not query a size hint for every object.
        struct CountingDelegate : QStyledItemDelegate {
            mutable int hints=0;
            QSize sizeHint(const QStyleOptionViewItem& option,const QModelIndex& index) const override {
                ++hints;
                return QStyledItemDelegate::sizeHint(option,index);
            }
        };
        for (bool uniform:{false,true}) {
            CountingDelegate delegate;
            QTreeWidget probe;
            probe.setItemDelegate(&delegate);
            probe.setUniformRowHeights(uniform);
            probe.resize(320,240);
            auto* parent=new QTreeWidgetItem(&probe,{"Objects"});
            for (int i=0;i<n;++i) {
                auto* row=new QTreeWidgetItem(parent,{QString::number(i)});
                row->setCheckState(0,Qt::Checked);
            }
            parent->setExpanded(true);
            auto* last=parent->child(n-1);
            QElapsedTimer elapsed;
            elapsed.start();
            probe.show();
            probe.scrollToItem(last);
            app.processEvents();
            const double ms=elapsed.nsecsElapsed()/1.e6;
            CHECK(probe.visualItemRect(last).intersects(probe.viewport()->rect()));
            if (uniform) CHECK(delegate.hints<n/2);
            std::printf("first scroll n=%d uniform=%d hints=%d ms=%.3f\n",n,int(uniform),delegate.hints,ms);
        }
        SceneModel large;
        QTreeWidget view;
        auto* group=new QTreeWidgetItem(&view);
        auto* layer=new QTreeWidgetItem(group);
        QHash<QString,QTreeWidgetItem*> map;
        QVector<SceneObject> objects;
        for (int i=0;i<n;++i) {
            SceneObject o;
            o.id=QString::number(i);
            o.vertices={{float(i),0,0}};
            objects.append(o);
            map.insert(o.id,new QTreeWidgetItem(layer,{o.id}));
        }
        CHECK(large.insertBatch(objects));
        ZKGuiSelection::bind(&view,&large,map,Qt::UserRole);
        auto sync=[&] {
            QElapsedTimer elapsed;
            elapsed.start();
            ZKGuiSelection::mirror(view,map,large.selectedIds(),&large,group);
            const auto ms=elapsed.nsecsElapsed()/1.e6;
            const auto mode=view.property("zkMirrorMode").toString();
            std::printf("tree n=%d mode=%s mirrorMs=%.3f\n",n,qPrintable(mode),ms);
            return mode;
        };
        CHECK(large.setSelection(large.objects().keys()) && sync()=="layers");
        CHECK(view.selectionModel()->selection().size()==1);
        CHECK(selectHit(large,"0",Qt::ControlModifier) && sync()=="delta");
        CHECK(!map["0"]->isSelected() && view.currentItem()==map["1"] && map["1"]->font(0).bold());
        CHECK(selectHit(large,"0",Qt::ControlModifier) && sync()=="delta");
        CHECK(map["0"]->isSelected() && !map["0"]->font(0).bold());
        CHECK(selectHit(large,"3",Qt::ControlModifier) && selectHit(large,"5",Qt::ControlModifier));
        CHECK(sync()=="complement" && view.selectedItems().size()==n-2);
        view.clearSelection();
        CHECK(sync()=="complement" && !map["3"]->isSelected() && view.selectedItems().size()==n-2);
        CHECK(sync()=="unchanged");
        std::puts("tree rows: layer, delta, primary, skipped revisions and native repair passed");
    }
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
    tree.clearSelection();
    app.processEvents();
    CHECK(tree.currentItem()==items["A"] && tree.selectedItems().size()==2);
    tree.setCurrentItem(items["C"]);
    app.processEvents();
    CHECK(tree.currentItem()==items["A"] && !items["C"]->isSelected() && items["D"]->isSelected());
    click("A",Qt::ControlModifier);
    CHECK(scene.selectedId()=="D" && tree.currentItem()==items["D"]);
    CHECK(items["D"]->font(0).bold() && !items["A"]->font(0).bold());
    click("D",Qt::ControlModifier|Qt::ShiftModifier);
    CHECK(scene.selectedIds().isEmpty() && tree.selectedItems().isEmpty());
    CHECK(!tree.currentItem());
    tree.setCurrentItem(items["C"]);
    app.processEvents();
    CHECK(tree.selectedItems().isEmpty());
    std::puts("tree mouse gestures: replace, add, toggle, remove passed");
    return 0;
}
