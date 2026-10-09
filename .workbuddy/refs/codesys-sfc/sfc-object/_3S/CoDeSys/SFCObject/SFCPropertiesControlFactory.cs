using System;
using System.Drawing;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{34AA04B6-EEC4-4d1b-A9C8-73060A73C3BC}")]
public class SFCPropertiesControlFactory : IPropertiesEditorViewFactory, IEditorViewFactory
{
	public string Description => Strings.GetString("SFCPropertiesControlFactory.Description");

	public string Name => Strings.GetString("SFCPropertiesControlFactory.Name");

	public Icon LargeIcon => SmallIcon;

	public Icon SmallIcon => Strings.GetIcon("SFCSmall.ico");

	public IPropertiesEditorView Create(IMetaObjectStub mos)
	{
		return (IPropertiesEditorView)(object)new SFCPropertiesControl();
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (!(objectType != null) || !typeof(IPOUObject).IsAssignableFrom(objectType) || embeddedObjectTypes == null || embeddedObjectTypes.Length != 2 || !typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]) || !typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]))
		{
			if (typeof(IActionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
			{
				return typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
			}
			return false;
		}
		return true;
	}
}
