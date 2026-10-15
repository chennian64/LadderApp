using System;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.CFCEditor;

public abstract class AbstractCFCEditorFactory : IModelessEditorViewFactory, IEditorViewFactory
{
	public abstract string Name { get; }

	public abstract string Description { get; }

	public abstract Icon SmallIcon { get; }

	public Icon LargeIcon => SmallIcon;

	protected abstract Type RequiredObjectType { get; }

	protected abstract bool RequiredDeclarationPart { get; }

	protected abstract bool PageOriented { get; }

	public abstract IEditorView Create();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (!RequiredObjectType.IsAssignableFrom(objectType))
		{
			return false;
		}
		if (embeddedObjectTypes == null)
		{
			return false;
		}
		if (RequiredDeclarationPart)
		{
			if (embeddedObjectTypes.Length != 2)
			{
				return false;
			}
			if (!typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
			{
				return false;
			}
			if (!typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]))
			{
				return false;
			}
			if (PageOriented && !typeof(ICFCSupportsPages).IsAssignableFrom(embeddedObjectTypes[1]))
			{
				return false;
			}
			if (!PageOriented && typeof(ICFCSupportsPages).IsAssignableFrom(embeddedObjectTypes[1]))
			{
				return false;
			}
		}
		else
		{
			if (embeddedObjectTypes.Length != 1)
			{
				return false;
			}
			if (!typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]))
			{
				return false;
			}
			if (PageOriented && !typeof(ICFCSupportsPages).IsAssignableFrom(embeddedObjectTypes[0]))
			{
				return false;
			}
			if (!PageOriented && typeof(ICFCSupportsPages).IsAssignableFrom(embeddedObjectTypes[0]))
			{
				return false;
			}
		}
		return true;
	}

	internal CFCEditor CreateImplementationEditor(IEditor parentEditor, ICFCImplementationObjectProvider implementationObjectProvider)
	{
		CFCEditor cFCEditor = new CFCEditor();
		cFCEditor.Initialize(parentEditor, implementationObjectProvider, PageOriented, readOnly: false);
		return cFCEditor;
	}
}
