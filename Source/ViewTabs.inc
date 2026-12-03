    enum ViewTab {ScopeTab,BandsTab,PositionTab};
    static constexpr int tabsCount=3;
    static constexpr float tabHeight=50.f,tabGap=16.f,tabPadding=27.f,powerWidth=46.f,screenCentre=619.f;
    struct TabArtwork { Rect bounds;Path caption; };
    std::array<TabArtwork,tabsCount> tabArtwork;

    void layoutTabs(){
        const auto font=uiFont(27.f,true)
            .withHorizontalScale(.80f).withExtraKerningFactor(.15f);
        constexpr const char* titles[]={"SCOPE","BANDS","POSITION"};
        std::array<float,tabsCount> widths{};
        float total=tabGap*(tabsCount-1);
        for(int i=0;i<tabsCount;++i){
            GlyphArrangement letters;
            letters.addLineOfText(font,titles[i],0,0);
            letters.createPath(tabArtwork[i].caption);
            widths[i]=tabArtwork[i].caption.getBounds().getWidth()+2*tabPadding+(i==ScopeTab?0.f:powerWidth);
            total+=widths[i];
        }
        float left=screenCentre-total/2;
        for(int i=0;i<tabsCount;++i){
            auto& tab=tabArtwork[i];
            tab.bounds={left,170,widths[i],tabHeight};
            auto title=tab.bounds;
            if(i!=ScopeTab)title.removeFromRight(powerWidth);
            const auto ink=tab.caption.getBounds().getCentre();
            const auto centre=title.getCentre();
            tab.caption.applyTransform(AffineTransform::translation(centre.x-ink.x,centre.y-ink.y));
            left+=widths[i]+tabGap;
        }
    }

    Rect viewTab(int index)const{return tabArtwork[size_t(index)].bounds;}

    Rect tabPowerZone(int index)const{
        return viewTab(index).removeFromRight(powerWidth);
    }

    // The original faceplate has two baked-in buttons. Reconstruct the
    // graphite behind them from the undisturbed pixels to either side.
    static void cleanTabBed(Image& face){
        if(!face.isValid())return;
        const juce::Rectangle<int> area(424-panelX,161-panelY,411,67);
        Image::BitmapData pixels(face,Image::BitmapData::readWrite);
        for(int y=area.getY();y<area.getBottom();++y){
            const auto left=pixels.getPixelColour(area.getX()-1,y);
            const auto right=pixels.getPixelColour(area.getRight(),y);
            for(int x=area.getX();x<area.getRight();++x)
                pixels.setPixelColour(x,y,left.interpolatedWith(right,(x-area.getX()+1.f)/(area.getWidth()+1.f)));
        }
    }

    void drawTabs(Graphics& g)const{
        const int shown=positionVisible?PositionTab:bands?BandsTab:ScopeTab;
        for(int index=0;index<tabsCount;++index){
            const auto box=viewTab(index);
            const bool selectedTab=index==shown;
            const bool hasPower=index!=ScopeTab;
            const auto outline=Colour(selectedTab?0xffff8c2f:0xff6d5f51);
            g.setColour(Colours::black.withAlpha(.32f));
            g.fillRoundedRectangle(box.translated(0,2),11);
            g.setGradientFill(ColourGradient(Colour(selectedTab?0xff492f20:0xff39332d),box.getCentreX(),box.getY(),
                                             Colour(selectedTab?0xff282019:0xff24201d),box.getCentreX(),box.getBottom(),false));
            g.fillRoundedRectangle(box,11);
            g.setColour(outline);g.drawRoundedRectangle(box.reduced(1),10,1.8f);

            g.setColour(Colour(selectedTab?0xffffa059:0xffc7baaa));
            g.fillPath(tabArtwork[size_t(index)].caption);
            if(!hasPower)continue;

            const bool enabled=p.value(index==BandsTab?BandsOn:PositionOn)>.5f;
            const auto power=tabPowerZone(index);
            const auto c=power.getCentre();
            g.setColour(outline.withAlpha(.54f));
            g.drawVerticalLine(roundToInt(power.getX()),box.getY()+7,box.getBottom()-7);
            if(enabled){
                g.setColour(Colour(0x24ff8c2f));g.fillEllipse(c.x-17,c.y-17,34,34);
            }
            g.setColour(Colour(enabled?0xffffa859:0xff85796e));
            Path symbol;
            symbol.addCentredArc(c.x,c.y+1,9,9,0,.62f,MathConstants<float>::twoPi-.62f,true);
            g.strokePath(symbol,PathStrokeType(2.f,PathStrokeType::curved,PathStrokeType::rounded));
            g.drawLine(c.x,c.y-11,c.x,c.y,2.f);
        }
    }

    bool clickTab(XY q){
        for(int index=0;index<tabsCount;++index){
            if(!viewTab(index).contains(q))continue;
            if(index!=ScopeTab && tabPowerZone(index).contains(q)){
                const int id=index==BandsTab?BandsOn:PositionOn;
                bool enabled=p.value(id)<.5f;
                if(id==BandsOn && !enabled)p.soloSlot.store(-1);
                oneShot(id,enabled?1.f:0.f);
            }else{
                useBands(index==BandsTab);
                positionVisible=index==PositionTab;
                scopeHover=false;scopeForce=0;
            }
            repaint();
            return true;
        }
        return false;
    }
