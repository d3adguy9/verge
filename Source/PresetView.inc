    static Rect presetBox(){return {620,56,493,58};}

    void drawPresetSelector(Graphics& g)const{
        const int chosen=p.selectedPreset();
        const bool clean=p.matchesPreset(chosen);
        String title=chosen<0?"Custom":factoryPresets[size_t(chosen)].name;
        if(chosen==0 && !clean)title="Custom";
        else if(chosen>0 && !clean)title+=" *";
        label(g,title,presetBox().reduced(50,0),30,Colour(0xff302720));
        const auto box=presetBox();
        const XY centre(box.getRight()-30,box.getCentreY());
        Path arrow;arrow.startNewSubPath(centre.x-6,centre.y-2);arrow.lineTo(centre);
        arrow.lineTo(centre.x+6,centre.y-2);
        g.setColour(Colour(0xff856954));
        g.strokePath(arrow,PathStrokeType(2.f,PathStrokeType::curved,PathStrokeType::rounded));
    }

    void showFactoryPresets(){
        finishEdit(true);
        PopupMenu menu;
        menu.setLookAndFeel(&bandMenuStyle);
        const int chosen=p.selectedPreset();
        const auto selected=[&](int i){return i==chosen && p.matchesPreset(i);};
        menu.addItem(1,"Init",true,selected(0));
        menu.addSeparator();
        for(auto category:factoryCategories){
            PopupMenu group;
            for(int i=1;i<int(factoryPresets.size());++i){
                const auto& preset=factoryPresets[size_t(i)];
                if(preset.category==category)group.addItem(i+1,preset.name,true,selected(i));
            }
            menu.addSubMenu(presetCategoryName(category),group);
        }
        const auto box=presetBox();
        const auto topLeft=localPoint(box.getPosition());
        const auto bottomRight=localPoint(box.getBottomRight());
        const auto anchor=localAreaToGlobal(juce::Rectangle<int>(topLeft,bottomRight));
        const auto options=PopupMenu::Options{}.withTargetComponent(this).withParentComponent(this)
            .withTargetScreenArea(anchor).withMinimumWidth(178).withStandardItemHeight(26);
        bandMenuOpen=true;
        menu.showMenuAsync(options,[safe=Component::SafePointer<Editor>(this)](int id){
            if(auto* editor=safe.getComponent()){
                editor->bandMenuOpen=false;
                if(id>0){
                    editor->p.loadFactoryPreset(id-1);
                    editor->selected=0;
                    editor->focusedEdge=editor->hoveredEdge=-1;
                }
                editor->repaint();
            }
        });
    }

    juce::Point<int> localPoint(XY point)const{
        return {roundToInt((point.x-panelX)*getWidth()/panelWidth),
                roundToInt((point.y-panelY)*getHeight()/panelHeight)};
    }
