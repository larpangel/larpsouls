"""Run in UE5.9 Python commandlet after Settings Lab compiled and enabled.
Modifies only local template IMC_MouseLook; no assets are included in source repo.
"""
import unreal
ctx=unreal.load_asset('/Game/Input/IMC_MouseLook')
assert ctx is not None, 'Expected stock mouse context'
config=ctx.get_editor_property('default_key_mappings')
mappings=list(config.get_editor_property('mappings'))
assert len(mappings)==1, 'Unexpected mouse context layout'
m=mappings[0]
assert m.get_editor_property('action').get_name()=='IA_MouseLook'
assert unreal.InputLibrary.key_is_axis2d(m.get_editor_property('key')), 'Expected a 2D mouse axis'
mods=list(m.get_editor_property('modifiers'))
names=[x.get_class().get_name() for x in mods]
assert names in (['InputModifierNegate'],['InputModifierNegate','LSPrecisionMouseModifier']), str(names)
assert not mods[0].get_editor_property('x') and mods[0].get_editor_property('y')
if len(mods)==1:
    cls=unreal.load_class(None,'/Script/LarpsoulsSettingsLab.LSPrecisionMouseModifier')
    assert cls is not None, 'Compile and enable Settings Lab first'
    mod=unreal.new_object(cls, outer=ctx, name='LarpsoulsPrecisionMouse')
    assert mod is not None
    m.set_editor_property('modifiers',mods+[mod])
    mappings[0]=m
    config.set_editor_property('mappings',mappings)
    ctx.set_editor_property('default_key_mappings',config)
    assert unreal.EditorAssetLibrary.save_loaded_asset(ctx, only_if_is_dirty=False)
actual=ctx.get_editor_property('default_key_mappings').get_editor_property('mappings')[0].get_editor_property('modifiers')
assert [x.get_class().get_name() for x in actual]==['InputModifierNegate','LSPrecisionMouseModifier']
unreal.log('ALICE_MOUSE_WIRED one modifier after Y negate; other contexts untouched')
