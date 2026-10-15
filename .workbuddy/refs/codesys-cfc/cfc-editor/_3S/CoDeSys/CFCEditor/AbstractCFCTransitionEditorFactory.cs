#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.TransitionEditor;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.CFCEditor;

public abstract class AbstractCFCTransitionEditorFactory : AbstractCFCEditorFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_IMPLEMENTATION_OBJECT_PROVIDER = new CFCTransitionImplementationObjectProvider();

	public override string Name => Strings.CFCTransitionEditorFactory_Name;

	public override string Description => Strings.CFCTransitionEditorFactory_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CFCTransitionSmall.ico");

	protected override Type RequiredObjectType => typeof(ITransitionObject);

	protected override bool RequiredDeclarationPart => false;

	public override IEditorView Create()
	{
		ITransitionEditor val = APEnvironment.CreateTransitionEditor();
		Debug.Assert(val != null);
		val.Initialize((IEditorView)(object)CreateImplementationEditor((IEditor)(object)val, CFC_IMPLEMENTATION_OBJECT_PROVIDER));
		return (IEditorView)(object)val;
	}
}
