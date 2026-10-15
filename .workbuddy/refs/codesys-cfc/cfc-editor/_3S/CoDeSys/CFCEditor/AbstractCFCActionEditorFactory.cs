#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.CFCEditor;

public abstract class AbstractCFCActionEditorFactory : AbstractCFCEditorFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_IMPLEMENTATION_OBJECT_PROVIDER = new CFCActionImplementationObjectProvider();

	public override string Name => Strings.CFCActionEditorFactory_Name;

	public override string Description => Strings.CFCActionEditorFactory_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CFCActionSmall.ico");

	protected override Type RequiredObjectType => typeof(IActionObject);

	protected override bool RequiredDeclarationPart => false;

	public override IEditorView Create()
	{
		IActionEditor val = APEnvironment.CreateActionEditor();
		Debug.Assert(val != null);
		val.Initialize((IEditorView)(object)CreateImplementationEditor((IEditor)(object)val, CFC_IMPLEMENTATION_OBJECT_PROVIDER));
		return (IEditorView)(object)val;
	}
}
