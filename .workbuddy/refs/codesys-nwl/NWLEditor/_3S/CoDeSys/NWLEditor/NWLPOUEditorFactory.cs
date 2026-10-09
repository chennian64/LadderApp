using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.POUEditor;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{15467B31-99EF-41c9-9C70-CD2EFA651033}")]
public class NWLPOUEditorFactory : NWLFactoryBase, IModelessEditorViewFactory, IEditorViewFactory
{
	public string Description => AdStrings.POUEditorFactoryDescription;

	public string Name => AdStrings.POUEditorFactoryName;

	public new Icon SmallIcon => Icons.NWLSmall;

	public static Guid TypeGuid => ((TypeGuidAttribute)typeof(NWLPOUEditorFactory).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;

	public IEditorView Create()
	{
		IPOUEditor val = APEnvironment.CreatePOUEditor();
		NWLEditor nWLEditor = new NWLEditor();
		INWLImplementationObjectProvider implObjectProvider = (INWLImplementationObjectProvider)(object)new NWLPOUImplementationObjectProvider();
		nWLEditor.Initialize((IEditor)(object)val, implObjectProvider);
		val.Initialize((IEditorView)(object)nWLEditor);
		return (IEditorView)(object)val;
	}
}
