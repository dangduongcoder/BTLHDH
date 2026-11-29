#pragma once

#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>

#include <initializer_list>

inline BMenuField* ChoiceField(const char* name, const char* label,
    std::initializer_list<const char*> choices)
{
    auto* menu = new BPopUpMenu(name);
    for (const char* choice : choices)
        menu->AddItem(new BMenuItem(choice, nullptr));
    menu->ItemAt(0)->SetMarked(true);
    return new BMenuField(name, label, menu);
}

inline int SelectedIndex(BMenuField* field)
{
    auto* menu = field->Menu();
    return menu->IndexOf(menu->FindMarked());
}
