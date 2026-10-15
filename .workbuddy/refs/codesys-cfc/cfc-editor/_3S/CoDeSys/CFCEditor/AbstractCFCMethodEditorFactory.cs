#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.MethodEditor;
using _3S.CoDeSys.MethodObject;

namespace _3S.CoDeSys.CFCEditor;

public abstract class AbstractCFCMethodEditorFactory : AbstractCFCEditorFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_IMPLEMENTATION_OBJECT_PROVIDER = new CFCMethodImplementationObjectProvider();

	public override string Name => Strings.CFCMethodEditorFactory_Name;

	public override string Description => Strings.CFCMethodEditorFactory_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CFCMethodSmall.ico");

	protected override Type RequiredObjectType => typeof(IPOUMethodObject);

	protected override bool RequiredDeclarationPart => true;

	public override IEditorView Create()
	{
		IMethodEditor val = APEnvironment.CreateMethodEditor();
		Debug.Assert(val != null);
		val.Initialize((IEditorView)(object)CreateImplementationEditor((IEditor)(object)val, CFC_IMPLEMENTATION_OBJECT_PROVIDER));
		return (IEditorView)(object)val;
	}
}
