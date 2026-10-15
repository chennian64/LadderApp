#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.PropertyObject;

namespace _3S.CoDeSys.CFCEditor;

public abstract class AbstractCFCPropertyAccessorEditorFactory : AbstractCFCEditorFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_IMPLEMENTATION_OBJECT_PROVIDER = new CFCPropertyAccessorImplementationObjectProvider();

	public override string Name => Strings.CFCPropertyEditorFactory_Name;

	public override string Description => Strings.CFCPropertyEditorFactory_Description;

	public override Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CFCPropertysmall.ico");

	protected override Type RequiredObjectType => typeof(IPropertyAccessorObject);

	protected override bool RequiredDeclarationPart => true;

	public override IEditorView Create()
	{
		IPropertyAccessorEditor val = APEnvironment.CreatePropertyAccessorEditor();
		Debug.Assert(val != null);
		val.Initialize((IEditorView)(object)CreateImplementationEditor((IEditor)(object)val, CFC_IMPLEMENTATION_OBJECT_PROVIDER));
		return (IEditorView)(object)val;
	}
}
