#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.TransitionEditor;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{40639471-63B3-4121-8EA8-035F41CEC0C5}")]
public class NWLTransitionEditorFactory : IHasDynamicIcons, IModelessEditorViewFactory, IEditorViewFactory
{
	private static readonly INWLImplementationObjectProvider NWL_IMPLEMENTATION_OBJECT_PROVIDER = (INWLImplementationObjectProvider)(object)new NWLTransitionImplementationObjectProvider();

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.NWLTransitionEditorFactory_Description;

	public string Name => Strings.NWLTransitionEditorFactory_Name;

	public Icon SmallIcon => Icons.NWLTransitionSmall;

	public IEditorView Create()
	{
		ITransitionEditor val = APEnvironment.CreateTransitionEditor();
		Debug.Assert(val != null);
		NWLEditor nWLEditor = new NWLEditor();
		nWLEditor.Initialize((IEditor)(object)val, NWL_IMPLEMENTATION_OBJECT_PROVIDER);
		val.Initialize((IEditorView)(object)nWLEditor);
		return (IEditorView)(object)val;
	}

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(ITransitionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
		}
		return false;
	}

	public Icon GetSmallIcon(IMetaObjectStub mos)
	{
		if (((IObjectManager2)APEnvironment.ObjectMgr).IsObjectLoaded(mos.ProjectHandle, mos.ObjectGuid))
		{
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(mos.ProjectHandle, mos.ObjectGuid);
			if (objectToRead != null)
			{
				IObject @object = objectToRead.Object;
				ITransitionObject val = (ITransitionObject)(object)((@object is ITransitionObject) ? @object : null);
				if (val != null)
				{
					IImplementationObject implementation = val.Implementation;
					string defaultViewMode = ((INWLImplementationObject)((implementation is INWLImplementationObject) ? implementation : null)).DefaultViewMode;
					if (defaultViewMode == "Ld")
					{
						return Icons.LDTransitionSmall;
					}
					if (defaultViewMode == "Il")
					{
						return Icons.ILTransitionSmall;
					}
				}
			}
		}
		return Icons.NWLTransitionSmall;
	}

	public Icon GetLargeIcon(IMetaObjectStub mos)
	{
		return SmallIcon;
	}
}
