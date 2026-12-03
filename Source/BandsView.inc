    static constexpr float leftX=125,rightX=1115,topY=278,bottomY=716;
    static constexpr float frequencyChipY=233;

    BandLayout bandMap()const{
        return BandLayout({{{p.value(Split),0},{p.value(Cut1),1},{p.value(Cut2),2}}},p.activeEdges());
    }
    static Rect plotBounds(){return {leftX,topY,rightX-leftX,bottomY-topY};}
    static float freqX(float f){
        return leftX+(rightX-leftX)*std::log(f/30.f)/std::log(20000.f/30);
    }
    static float xFreq(float x){
        return 30*std::pow(20000.f/30,jlimit(0.f,1.f,(x-leftX)/(rightX-leftX)));
    }
    static float bandY(float width){return bottomY-(bottomY-topY)*width/200;}
    float edgeHz(int edge,bool upper)const{
        return edge>=0?p.value(cutIds[edge]):(upper?20000.f:30.f);
    }
    Rect widthReadout(DisplayBand band)const{
        const float left=freqX(edgeHz(band.lower,false)),right=freqX(edgeHz(band.upper,true));
        const float x=jlimit(leftX+39,rightX-39,(left+right)/2);
        const float y=bandY(p.value(widthIds[band.slot]));
        return {x-37,y<topY+42?y+15:y-43,74,30};
    }
    Rect frequencyReadout(int edge)const{
        const float x=jlimit(leftX+63,rightX-63,freqX(edgeHz(edge,false)));
        return {x-62,frequencyChipY,124,35};
    }
    int selectedIndex(const BandLayout& map)const{
        return jmax(0,map.indexForSlot(selected));
    }
    int displayedEdge()const{
        const auto active=p.activeEdges();
        if(hoveredEdge>=0 && active[hoveredEdge])return hoveredEdge;
        return focusedEdge>=0 && active[focusedEdge]?focusedEdge:-1;
    }
    int hoveredBoundary(XY q,const BandLayout& map)const{
        if(!plotBounds().expanded(0,12).contains(q))return -1;
        float nearest=11;
        int found=-1;
        for(int j=0;j<map.count-1;++j){
            int edge=map.bands[j].upper;
            float distance=std::abs(q.x-freqX(edgeHz(edge,true)));
            if(distance<nearest){nearest=distance;found=edge;}
        }
        return found;
    }
    int bandAt(XY q,const BandLayout& map)const{
        if(!plotBounds().contains(q))return -1;
        for(int j=0;j<map.count-1;++j)
            if(q.x<freqX(edgeHz(map.bands[j].upper,true)))return j;
        return map.count-1;
    }
    bool showWidthReadout(const BandLayout& map,int index)const{
        int current=selectedIndex(map);
        if(index==current)return true;
        auto band=map.bands[index];
        return freqX(edgeHz(band.upper,true))-freqX(edgeHz(band.lower,false))>=90
               && !widthReadout(band).intersects(widthReadout(map.bands[current]).expanded(6,0));
    }
    int bandTarget(XY q)const{
        if(!bands)return -1;
        auto map=bandMap();
        if(int edge=hoveredBoundary(q,map);edge>=0)return cutIds[edge];
        if(int index=bandAt(q,map);index>=0)return widthIds[map.bands[index].slot];
        return -1;
    }
    float limitedCut(int id,float value)const{
        const auto map=bandMap();
        float low=50,high=16000;
        for(int j=0;j<map.count;++j){
            auto band=map.bands[j];
            if(band.upper>=0 && cutIds[band.upper]==id && band.lower>=0)
                low=std::ceil(edgeHz(band.lower,false)*1.12f);
            if(band.lower>=0 && cutIds[band.lower]==id && band.upper>=0)
                high=std::floor(edgeHz(band.upper,true)/1.12f);
        }
        return low<=high?jlimit(low,high,value):p.value(id);
    }
    void selectBand(int slot){
        selected=slot;
        focusedEdge=hoveredEdge=-1;
        if(p.soloSlot.load()>=0)p.soloSlot.store(slot);
    }
    void insertAt(float f){
        auto active=p.activeEdges();
        const int edge=!active[1]?1:!active[2]?2:!active[0]?0:-1;
        if(edge<0)return;
        const auto map=bandMap();
        for(int j=0;j<map.count;++j){
            auto band=map.bands[j];
            const float low=jmax(50.f,std::ceil(edgeHz(band.lower,false)*1.12f));
            const float high=jmin(16000.f,std::floor(edgeHz(band.upper,true)/1.12f));
            if(f<low || f>high)continue;
            if(active[0] && p.value(UseSplit)<.5f)oneShot(UseSplit,1);
            oneShot(widthIds[edge+1],p.value(widthIds[band.slot]));
            oneShot(cutIds[edge],f);
            oneShot(edgeActiveIds[edge],1);
            p.soloSlot.store(-1);
            selectBand(edge+1);
            return;
        }
    }
    void deleteBand(int slot){
        const auto map=bandMap();
        const int edge=map.edgeToDelete(slot);
        if(edge<0)return;

        p.soloSlot.store(-1);
        if(slot==0){
            // Body has no lower crossover. Its neighbour takes over the bottom range.
            oneShot(Body,p.value(widthIds[edge+1]));
            selectBand(0);
        }else{
            selectBand(map.bands[map.indexForSlot(slot)-1].slot);
        }
        oneShot(edgeActiveIds[edge],0);
    }
    void openBandMenu(const MouseEvent& e,int index,const BandLayout& map){
        const auto slot=map.bands[index].slot;
        const bool solo=p.soloSlot.load()==slot;
        selected=slot;
        hoveredEdge=focusedEdge=-1;
        repaint();

        PopupMenu menu;
        menu.setLookAndFeel(&bandMenuStyle);
        menu.addItem(1,"Solo",p.value(BandsOn)>.5f,solo);
        menu.addItem(2,"Reset Width");
        menu.addSeparator();
        menu.addItem(3,"Delete Band",map.edgeToDelete(slot)>=0);
        const auto options=PopupMenu::Options{}.withTargetComponent(this).withParentComponent(this)
            .withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}).withMinimumWidth(146).withStandardItemHeight(27);
        bandMenuOpen=true;
        menu.showMenuAsync(options,[safe=Component::SafePointer<Editor>(this),slot](int action){
            if(auto* editor=safe.getComponent()){
                editor->bandMenuOpen=false;
                if(!editor->bands || editor->bandMap().indexForSlot(slot)<0)return;
                if(action==1 && editor->p.value(BandsOn)>.5f)
                    editor->p.soloSlot.store(editor->p.soloSlot.load()==slot?-1:slot);
                if(action==2)editor->oneShot(widthIds[slot],100);
                if(action==3)editor->deleteBand(slot);
                editor->repaint();
            }
        });
    }
    void useBands(bool on){
        finishEdit(true);
        positionVisible=false;
        bands=on;p.showSpectrum.store(on);
        if(!on){p.soloSlot.store(-1);hoveredEdge=focusedEdge=-1;}
        repaint();
    }
    void startEdit(int id,Rect box){
        editing=id;
        editBox.setBounds(roundToInt((box.getX()-panelX)*getWidth()/panelWidth),
                          roundToInt((box.getY()-panelY)*getHeight()/panelHeight),
                          roundToInt(box.getWidth()*getWidth()/panelWidth),
                          roundToInt(box.getHeight()*getHeight()/panelHeight));
        editBox.setText(String(roundToInt(p.value(id))),false);
        editBox.setVisible(true);editBox.toFront(false);editBox.grabKeyboardFocus();editBox.selectAll();
    }
    void finishEdit(bool commit){
        if(editing<0)return;
        int id=editing;editing=-1;
        auto input=editBox.getText().trim();
        if(commit && input.isNotEmpty() && input.containsOnly("0123456789")){
            auto number=input.getFloatValue();
            oneShot(id,isCut(id)?limitedCut(id,number):number);
        }
        editBox.setVisible(false);repaint();
    }
    bool editReadout(XY q){
        if(int edge=displayedEdge();edge>=0 && frequencyReadout(edge).contains(q)){
            focusedEdge=edge;
            startEdit(cutIds[edge],frequencyReadout(edge));
            return true;
        }
        auto map=bandMap();
        for(int j=0;j<map.count;++j){
            auto band=map.bands[j];
            auto box=widthReadout(band);
            if(showWidthReadout(map,j) && box.contains(q)){
                selectBand(band.slot);
                startEdit(widthIds[band.slot],box);
                return true;
            }
        }
        return false;
    }
    void drawBands(Graphics& g){
        const auto map=bandMap();
        const auto current=map.bands[selectedIndex(map)];
        const int solo=p.soloSlot.load();
        const int edge=displayedEdge();

        const float selectedLeft=freqX(edgeHz(current.lower,false));
        const float selectedRight=freqX(edgeHz(current.upper,true));
        g.setColour(orange.withAlpha(.10f));
        g.fillRect(Rect(selectedLeft,topY,selectedRight-selectedLeft,bottomY-topY));

        Path spectrum;spectrum.startNewSubPath(leftX,bottomY);
        for(size_t i=0;i<analyser.levels.size();++i){
            float x=leftX+(rightX-leftX)*i/(analyser.levels.size()-1);
            spectrum.lineTo(x,bottomY-(bottomY-topY)*.76f*analyser.levels[i]);
        }
        spectrum.lineTo(rightX,bottomY);spectrum.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0x489a938b),leftX,topY,Colour(0x159a938b),leftX,bottomY,false));
        g.fillPath(spectrum);
        for(int v:{0,50,100,150,200}){
            float y=bandY(float(v));g.setColour(Colour(v==100?0xff58473a:0xff413b35));
            g.drawHorizontalLine(roundToInt(y),leftX,rightX);
            label(g,String(v)+"%",Rect(60,y-15,62,30),20,Colours::lightgrey);
        }
        for(int f:{50,100,250,500,1000,2000,5000,10000,20000}){
            float x=freqX(float(f));
            g.setColour(Colour(0xff3d3731));g.drawVerticalLine(roundToInt(x),topY,bottomY);
            label(g,f>=1000?String(f/1000)+"k":String(f),Rect(x-30,bottomY+6,60,30),19,Colours::lightgrey);
        }
        for(int j=0;j<map.count;++j){
            auto band=map.bands[j];
            const float x0=freqX(edgeHz(band.lower,false)),x1=freqX(edgeHz(band.upper,true));
            const float y=bandY(p.value(widthIds[band.slot])),x=(x0+x1)/2;
            if(band.upper>=0){
                bool lit=band.upper==edge;
                g.setColour(Colour(lit?0xffe8a06a:0xff816343));
                g.drawLine(x1,topY,x1,bottomY,lit?2.4f:1.6f);
                Path marker;marker.addTriangle(x1-6,topY-7,x1+6,topY-7,x1,topY+2);g.fillPath(marker);
                g.setColour(orange);
                g.drawLine(x1,y,x1,bandY(p.value(widthIds[map.bands[j+1].slot])),2);
            }
            const bool lit=band.slot==current.slot;
            g.setColour(Colour(lit?0xffffa35b:0xffdc823f));g.drawLine(x0,y,x1,y,lit?3.5f:2.4f);
            g.setColour(Colour(0xff201c19));g.fillEllipse(x-11,y-11,22,22);
            g.setColour(Colour(lit?0xffffc18a:0xffeddcc9));g.fillEllipse(x-7,y-7,14,14);
            if(solo==band.slot && x1-x0>=50){
                label(g,"SOLO",Rect(x0,topY+12,x1-x0,27),17,Colour(0xffe6a370));
            }
        }
        for(int j=0;j<map.count;++j){
            if(!showWidthReadout(map,j))continue;
            const auto band=map.bands[j];
            const auto box=widthReadout(band);
            const bool lit=band.slot==current.slot;
            g.setColour(Colour(lit?0xff3d2c22:0xff25221f));g.fillRoundedRectangle(box,6);
            g.setColour(Colour(lit?0xffa2633d:0xff53463c));g.drawRoundedRectangle(box,6,1);
            label(g,String(roundToInt(p.value(widthIds[band.slot])))+"%",box,22,Colours::ivory);
        }
        if(edge>=0){
            const auto box=frequencyReadout(edge);
            g.setColour(Colour(0xff3d2c22));g.fillRoundedRectangle(box,7);
            g.setColour(Colour(0xffa2633d));g.drawRoundedRectangle(box,7,1);
            label(g,String(roundToInt(edgeHz(edge,false)))+" Hz",box,22,Colours::ivory);
        }
    }
