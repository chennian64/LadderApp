#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.POUObject;

namespace _3S.CoDeSys.CFCEditor;

public abstract class AbstractCFCPOUEditorFactory : AbstractCFCEditorFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_IMPLEMENTATION_OBJECT_PROVIDER = new CFCPOUImplementationObjectProvider();

	public override string Name => Strings.CFCPOUEditorFactory_Name;

	public override string Description => Strings.CFCPOUEditorFactory_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CFCSmall.ico");

	protected override Type RequiredObjectType => typeof(IPOUObject);

	protected override bool RequiredDeclarationPart => true;

	public override IEditorView Create()
	{
		IPOUEditor val = APEnvironment.CreatePOUEditor();
		Debug.Assert(val != null);
		val.Initialize((IEditorView)(object)CreateImplementationEditor((IEditor)(object)val, CFC_IMPLEMENTATION_OBJECT_PROVIDER));
		return (IEditorView)(object)val;
	}
}
