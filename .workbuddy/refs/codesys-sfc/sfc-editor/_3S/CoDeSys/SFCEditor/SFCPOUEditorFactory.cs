using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{66F6B514-42CD-40aa-BEF8-084BCB3B2D05}")]
public class SFCPOUEditorFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	private static readonly ISFCImplementationObjectProvider SFC_IMPLEMENTATION_OBJECT_PROVIDER = (ISFCImplementationObjectProvider)(object)new SFCPOUImplementationObjectProvider();

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.GetString("POUEditor.Factory.Description");

	public string Name => Strings.GetString("POUEditor.Factory.Name");

	public Icon SmallIcon => Strings.GetIcon("SFCSmall.ico");

	public static Guid TypeGuid => ((TypeGuidAttribute)typeof(SFCPOUEditorFactory).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;

	public IEditorView Create()
	{
		IPOUEditor val = APEnvironment.CreatePOUEditor();
		SFCEditor sFCEditor = new SFCEditor();
		sFCEditor.Initialize((IEditor)(object)val, SFC_IMPLEMENTATION_OBJECT_PROVIDER);
		val.Initialize((IEditorView)(object)sFCEditor);
		return (IEditorView)(object)val;
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPOUObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}
}
