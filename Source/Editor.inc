#if !defined(VERGE_EMBEDDED_ASSETS)
extern "C" IMAGE_DOS_HEADER __ImageBase;
#endif
class Editor final:public AudioProcessorEditor, private Timer{
    using XY=juce::Point<float>;
    using Rect=juce::Rectangle<float>;
    using Trace=std::array<float,91>;
    static constexpr int panelX=26,panelY=40,panelWidth=1621,panelHeight=857;
    static Font uiFont(float height,bool bold){
#if defined(VERGE_EMBEDDED_ASSETS)
        static const auto regular=Typeface::createSystemTypefaceFor(VergeAssets::BarlowSemiCondensedRegular_ttf,
            VergeAssets::BarlowSemiCondensedRegular_ttfSize);
        static const auto heavy=Typeface::createSystemTypefaceFor(VergeAssets::BarlowSemiCondensedBold_ttf,
            VergeAssets::BarlowSemiCondensedBold_ttfSize);
        const auto& face=bold?heavy:regular;
        if(face!=nullptr)return Font(FontOptions(face).withHeight(height));
#endif
        return Font(FontOptions("Bahnschrift",height,bold?Font::bold:Font::plain));
    }
    struct BandMenuStyle : LookAndFeel_V4{
        Font getPopupMenuFont()override{return uiFont(15.f,false);}
    };
public:
    explicit Editor(Processor& proc):AudioProcessorEditor(proc),p(proc){
#if defined(VERGE_EMBEDDED_ASSETS)
        skin=ImageFileFormat::loadFrom(VergeAssets::skin_png,VergeAssets::skin_pngSize);
#else
        auto module=reinterpret_cast<HMODULE>(&__ImageBase);
        auto load=[module](int id){
            auto resource=FindResourceW(module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
            return resource?ImageFileFormat::loadFrom(LockResource(LoadResource(module,resource)),SizeofResource(module,resource)):Image{};
        };
        skin=load(101);
#endif
        cleanTabBed(skin);
        layoutTabs();scopeGrid=makeScopeGrid();
        addChildComponent(editBox);
        editBox.setInputRestrictions(5,"0123456789");
        editBox.setJustification(Justification::centred);
        editBox.setColour(TextEditor::backgroundColourId,Colour(0xff302922));
        editBox.setColour(TextEditor::textColourId,Colours::ivory);
        editBox.setColour(TextEditor::focusedOutlineColourId,orange);
        editBox.onReturnKey=[this]{finishEdit(true);};
        editBox.onEscapeKey=[this]{finishEdit(false);};
        editBox.onFocusLost=[this]{finishEdit(true);};
        bandMenuStyle.setColour(PopupMenu::backgroundColourId,Colour(0xff2b2420));
        bandMenuStyle.setColour(PopupMenu::textColourId,Colour(0xfff0deca));
        bandMenuStyle.setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff593a2a));
        bandMenuStyle.setColour(PopupMenu::highlightedTextColourId,Colour(0xffffc792));
        setSize(908,480);startTimerHz(30);
    }
    ~Editor()override{stopTimer();if(bandMenuOpen)PopupMenu::dismissAllActiveMenus();editBox.onFocusLost=nullptr;endDrag();p.showSpectrum.store(false);p.soloSlot.store(-1);}
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xffddd3c4));
        g.addTransform(AffineTransform::translation(-panelX,-panelY)
                           .scaled(getWidth()/float(panelWidth),getHeight()/float(panelHeight)));
        const Rect panel(panelX,panelY,panelWidth,panelHeight);
        if(skin.isValid())g.drawImage(skin,panel);
        if(positionVisible)drawPosition(g);else if(bands)drawBands(g);else drawScope(g);
        drawTabs(g);
        drawPresetSelector(g);
        knob(g,Width,1404,315,144,Rect(1320,527,170,47));
        knob(g,Punch,1299,657,63,Rect(1231,777,137,45));
        knob(g,Guard,1531,657,63,Rect(1450,777,163,45));
        float thumb=157+485*p.value(Mix)*.01f;
        g.setColour(Colour(0xffdb6308));g.fillRoundedRectangle(156,840,jmax(1.f,thumb-156),15,7);
        g.setGradientFill(ColourGradient(Colour(0xfffaf0df),thumb,826,Colour(0xffc7b9a7),thumb,869,false));
        g.fillRoundedRectangle(thumb-16,826,32,41,11);
        g.setColour(Colour(0xff594b3d));g.drawRoundedRectangle(thumb-16,826,32,41,11,1.8f);g.drawLine(thumb,831,thumb,861,2);
        label(g,String(roundToInt(p.value(Mix)))+"%",Rect(659,819,88,56),35,orange);
        if(p.value(Mono)>.5f)active(g,Rect(794,821,199,50));
        if(p.value(Delta)>.5f)active(g,Rect(1021,821,145,50));
        if(p.value(Power)<.5f){g.setColour(Colours::black.withAlpha(.4f));g.fillEllipse(1554,52,62,62);}
    }
    void mouseDown(const MouseEvent& e)override{
        auto q=point(e);endDrag();
        if(e.mods.isPopupMenu()){
            if(bands){
                const auto map=bandMap();
                const int index=bandAt(q,map);
                if(index>=0)openBandMenu(e,index,map);
            }
            return;
        }
        if(clickTab(q))return;
        if(presetBox().contains(q)){showFactoryPresets();return;}
        if(positionVisible && inPad(q)){
            padDrag=true;param(PositionX)->beginChangeGesture();param(PositionY)->beginChangeGesture();setPoint(q);return;
        }
        if(bands && editReadout(q)){repaint();return;}
        for(auto id:{Power,Mono,Delta})if(target(q)==id){
            const bool on=p.value(id)<.5f;
            if(on&&id!=Power)oneShot(id==Mono?Delta:Mono,0);
            oneShot(id,on?1.f:0.f);repaint();return;
        }
        dragged=target(q);if(dragged<0)return;
        for(int i=0;i<4;++i)if(dragged==widthIds[i])selectBand(i);
        for(int i=0;i<3;++i)if(dragged==cutIds[i])focusedEdge=hoveredEdge=i;
        start=q;startV=p.value(dragged);param(dragged)->beginChangeGesture();
        if(dragged==Mix)move(q,false);
    }
    void mouseDrag(const MouseEvent& e)override{
        if(padDrag)setPoint(point(e));
        else if(dragged>=0)move(point(e),e.mods.isShiftDown());
    }
    void mouseUp(const MouseEvent&)override{endDrag();}
    void mouseMove(const MouseEvent& e)override{
        const auto q=point(e);
        if(!bands && !positionVisible){
            scopeHover=hit(q,65,228,1104,542);
            if(scopeHover){
                if(scopeForce<.01f)scopeCursor=q;
                scopeTarget=q;
            }
            return;
        }
        if(!bands)return;
        if(int edge=displayedEdge();edge>=0 && q.y>=frequencyChipY
            && q.y<=topY && std::abs(q.x-frequencyReadout(edge).getCentreX())<=62){
            hoveredEdge=edge;
            return;
        }
        hoveredEdge=hoveredBoundary(q,bandMap());
        repaint();
    }
    void mouseExit(const MouseEvent&)override{hoveredEdge=-1;scopeHover=false;repaint();}
    void mouseDoubleClick(const MouseEvent& e)override{
        if(e.mods.isPopupMenu() || editing>=0)return;
        endDrag();auto q=point(e);int id=target(q);
        if(positionVisible && inPad(q)){oneShot(PositionX,0);oneShot(PositionY,0);repaint();return;}
        if(bands && bandTarget(q)>=0){
            if(!isCut(id))insertAt(xFreq(q.x));
            repaint();return;
        }
        if(id>=0 && id<Power)oneShot(id,initial[id]);
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel)override{
        int id=target(point(e));if(id<0||(id>=Power && id<=Delta))return;
        float step=isCut(id)?jmax(10.f,p.value(id)*.05f):id==Guard?5.f:1.f;
        auto next=p.value(id)+(wheel.deltaY>0?step:-step);
        oneShot(id,isCut(id)?limitedCut(id,next):next);
    }
private:
    Processor& p;Image skin,scopeGrid;
    TextEditor editBox;
    BandMenuStyle bandMenuStyle;
    int selected=0,editing=-1,focusedEdge=-1,hoveredEdge=-1;
    bool bandMenuOpen=false;
    BandSpectrum analyser;Colour orange{0xffbc500a};
    bool bands=false,positionVisible=false,padDrag=false;
    int dragged=-1;float startV=0;XY start;
    XY scopeCursor,scopeTarget;
    bool scopeHover=false;
    float scopeForce=0;
    Trace dry{},wet{};
    RangedAudioParameter* param(int i){return p.state.getParameter(keys[i]);}
    void set(int id,float v){auto* a=param(id);a->setValueNotifyingHost(a->convertTo0to1(jlimit(minimum(id),maximum[id],v)));}
    void oneShot(int id,float v){auto* a=param(id);a->beginChangeGesture();set(id,v);a->endChangeGesture();}
    void endDrag(){
        if(dragged>=0){param(dragged)->endChangeGesture();dragged=-1;}
        if(padDrag){param(PositionX)->endChangeGesture();param(PositionY)->endChangeGesture();padDrag=false;}
    }
    XY point(const MouseEvent& e)const{return {panelX+e.position.x*panelWidth/getWidth(),panelY+e.position.y*panelHeight/getHeight()};}
    static bool hit(XY q,float x,float y,float w,float h){return Rect(x,y,w,h).contains(q);}
    static void label(Graphics& g,String text,Rect r,float h,Colour c){
        g.setColour(c);g.setFont(uiFont(h,true));g.drawText(text,r,Justification::centred,false);
    }
    void active(Graphics& g,Rect r){g.setColour(orange);g.drawRoundedRectangle(r,12,3);}
    void knob(Graphics& g,int id,float x,float y,float r,Rect readout){
        const float norm=p.value(id)/maximum[id],angle=(norm*1.5f-.75f)*MathConstants<float>::pi;
        float a0=id==Guard?-MathConstants<float>::pi*.75f:(id==Width?0.f:-MathConstants<float>::pi*.75f);
        Path path;path.addCentredArc(x,y,r,r,0,jmin(a0,angle),jmax(a0,angle),true);
        g.setColour(orange);g.strokePath(path,PathStrokeType(id==Width?4.7f:3.f));
        const XY d(std::sin(angle),-std::cos(angle)),c(x,y);
        g.setColour(Colour(0xff242019));g.drawLine(Line<float>(c+d*(r*.54f),c+d*(r*.87f)),id==Width?4.f:3.f);
        label(g,String(roundToInt(p.value(id)))+(id==Guard?" Hz":"%"),readout,id==Width?40.f:34.f,orange);
    }
#include "BandsView.inc"
#include "PositionView.inc"
#include "ViewTabs.inc"
#include "PresetView.inc"
#include "ScopeGrid.inc"
    int target(XY q)const{
        if(hit(q,1548,45,77,76))return Power;
        if(hit(q,792,817,205,61))return Mono;if(hit(q,1019,817,154,61))return Delta;
        if(hit(q,146,818,603,62))return Mix;
        if(hit(q,1223,146,353,427))return Width;
        if(hit(q,1218,577,172,241))return Punch;
        if(hit(q,1430,576,204,242))return Guard;
        return bandTarget(q);
    }
    void move(XY q,bool fine){
        float v=startV+(start.y-q.y)*maximum[dragged]/260*(fine?.18f:1.f);
        if(isCut(dragged))v=limitedCut(dragged,xFreq(q.x));
        if(dragged==Body||dragged==Air||dragged==W1||dragged==W2)v=startV+(start.y-q.y)*200/(bottomY-topY)*(fine?.18f:1.f);
        if(dragged==Mix)v=(q.x-157)/4.85f;
        set(dragged,v);repaint();
    }
    void drawScope(Graphics& g){
        drawScopeGrid(g);
        const XY base(619,775);float peak=.12f;
        for(int k=0;k<91;k++)peak=jmax(peak,jmax(dry[k],wet[k]));
        for(float angle:{-.87f,-.43f,0.f,.43f,.87f}){
            const XY span(std::sin(angle)*565,-std::cos(angle)*554);
            g.setColour(Colour(0xff51473d).withAlpha(.62f));
            if(scopeForce<.006f){
                g.drawLine(Line<float>(base,base+span),1);
                continue;
            }
            Path ray;
            ray.startNewSubPath(base);
            for(int step=1;step<=24;++step){
                const float t=step/24.f;
                const auto point=base+span*t;
                const auto pull=scopeCursor-point;
                const float falloff=jmax(0.f,1.f-pull.getDistanceFromOrigin()/165.f);
                const float pinned=4*t*(1-t);
                ray.lineTo(point+pull*(.48f*scopeForce*pinned*falloff*falloff));
            }
            g.strokePath(ray,PathStrokeType(1.f));
        }
        for(int channel=0;channel<2;++channel){
            auto& shape=channel?wet:dry;auto hue=channel?Colour(0xffff841b):Colour(0xffc4bdaf);
            for(int layer=1;layer<=13;++layer){
                Path outline;outline.startNewSubPath(base);XY prev=base;
                for(int k=0;k<91;++k){
                    float a=(k/90.f-.5f)*MathConstants<float>::pi;
                    float radius=535.f*std::sqrt(shape[k]/peak)*(.45f+.55f*layer/13.f);
                    XY at=base+XY(std::sin(a)*radius,-std::cos(a)*radius);
                    auto halfway=(prev+at)*.5f;outline.quadraticTo(prev,halfway);prev=at;
                }
                outline.lineTo(prev);outline.closeSubPath();
                g.setColour(hue.withAlpha(.014f));g.fillPath(outline);
                g.setColour(hue.withAlpha(layer==13?.8f:.19f));g.strokePath(outline,PathStrokeType(layer==13?1.8f:1.f));
            }
        }
    }
    void timerCallback()override{
        if(!bands && !positionVisible){
            scopeCursor+=(scopeTarget-scopeCursor)*.28f;
            scopeForce+=((scopeHover?1.f:0.f)-scopeForce)*(scopeHover?.28f:.19f);
        }
        if(bands){
            int ready=p.spectrumQueue.getNumReady();
            {auto read=p.spectrumQueue.read(ready);read.forEach([&](int i){
                const auto& sample=p.spectrumSamples[i];analyser.push(sample[0],sample[1]);
            });}
            analyser.update(p.displayRate.load(),ready>0);
        }
        Trace a{},b{};
        auto collect=[](Trace& t,float mid,float side){
            float angle=std::atan2(mid<0?-side:side,std::abs(mid));
            int k=jlimit(0,90,roundToInt((angle/MathConstants<float>::pi+.5f)*90));
            t[k]=jmax(t[k],std::hypot(mid,side));
        };
        {auto read=p.fifo.read(p.fifo.getNumReady());
        read.forEach([&](int i){auto f=p.samples[(size_t)i];collect(a,f.mid,f.side);collect(b,f.postMid,f.postSide);});}
        for(int k=0;k<91;++k){
            auto envelope=[k](const Trace& t){return jmax(t[k],.68f*jmax(t[jmax(0,k-1)],t[jmin(90,k+1)]));};
            dry[k]=jmax(dry[k]*.79f,envelope(a));wet[k]=jmax(wet[k]*.79f,envelope(b));
        }
        repaint();
    }
};

