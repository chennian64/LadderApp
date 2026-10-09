#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{AC86D9CC-2585-48b6-B1A8-27D6FCEEDB12}")]
public class SFCActionEditorFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	private static readonly ISFCImplementationObjectProvider SFC_IMPLEMENTATION_OBJECT_PROVIDER = (ISFCImplementationObjectProvider)(object)new SFCActionImplementationObjectProvider();

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.GetString("ActionEditor.Factory.Description");

	public string Name => Strings.GetString("ActionEditor.Factory.Name");

	public Icon SmallIcon => Strings.GetIcon("SFCActionSmall.ico");

	public IEditorView Create()
	{
		IActionEditor val = APEnvironment.CreateActionEditor();
		Debug.Assert(val != null);
		SFCEditor sFCEditor = new SFCEditor();
		sFCEditor.Initialize((IEditor)(object)val, SFC_IMPLEMENTATION_OBJECT_PROVIDER);
		val.Initialize((IEditorView)(object)sFCEditor);
		return (IEditorView)(object)val;
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IActionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
		}
		return false;
	}
}
