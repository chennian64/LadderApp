#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.MethodEditor;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.TransitionEditor;

namespace _3S.CoDeSys.CFCEditor;

public static class ParentEditorFactory
{
	public static IEditor Create(IEditorView implementationEditor, int nProjectHandle, Guid objGuid, ICFCImplementationObjectProvider implObjProvider)
	{
		Debug.Assert(implementationEditor != null);
		Debug.Assert(implObjProvider != null);
		if (implObjProvider is CFCActionImplementationObjectProvider)
		{
			return (IEditor)(object)CreateActionEditor(implementationEditor, nProjectHandle, objGuid);
		}
		if (implObjProvider is CFCPOUImplementationObjectProvider)
		{
			return (IEditor)(object)CreatePOUEditor(implementationEditor, nProjectHandle, objGuid);
		}
		if (implObjProvider is CFCMethodImplementationObjectProvider)
		{
			return (IEditor)(object)CreateMethodEditor(implementationEditor, nProjectHandle, objGuid);
		}
		if (implObjProvider is CFCTransitionImplementationObjectProvider)
		{
			return (IEditor)(object)CreateTransitionEditor(implementationEditor, nProjectHandle, objGuid);
		}
		if (implObjProvider is CFCPropertyAccessorImplementationObjectProvider)
		{
			return (IEditor)(object)CreatePropertyAccessorEditor(implementationEditor, nProjectHandle, objGuid);
		}
		return null;
	}

	public static IPOUEditor CreatePOUEditor(IEditorView implementationEditor, int nProjectHandle, Guid objGuid)
	{
		IPOUEditor obj = APEnvironment.CreatePOUEditor();
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, objGuid);
		Debug.Assert(metaObjectStub != null);
		obj.Initialize(implementationEditor);
		((IEditor)obj).SetObject(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
		return obj;
	}

	public static IMethodEditor CreateMethodEditor(IEditorView implementationEditor, int nProjectHandle, Guid objGuid)
	{
		IMethodEditor obj = APEnvironment.CreateMethodEditor();
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, objGuid);
		Debug.Assert(metaObjectStub != null);
		obj.Initialize(implementationEditor);
		((IEditor)obj).SetObject(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
		return obj;
	}

	public static IActionEditor CreateActionEditor(IEditorView implementationEditor, int nProjectHandle, Guid objGuid)
	{
		IActionEditor obj = APEnvironment.CreateActionEditor();
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, objGuid);
		Debug.Assert(metaObjectStub != null);
		obj.Initialize(implementationEditor);
		((IEditor)obj).SetObject(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
		return obj;
	}

	public static ITransitionEditor CreateTransitionEditor(IEditorView implementationEditor, int nProjectHandle, Guid objGuid)
	{
		ITransitionEditor obj = APEnvironment.CreateTransitionEditor();
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, objGuid);
		Debug.Assert(metaObjectStub != null);
		obj.Initialize(implementationEditor);
		((IEditor)obj).SetObject(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
		return obj;
	}

	public static IPropertyAccessorEditor CreatePropertyAccessorEditor(IEditorView implementationEditor, int nProjectHandle, Guid objGuid)
	{
		IPropertyAccessorEditor obj = APEnvironment.CreatePropertyAccessorEditor();
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(nProjectHandle, objGuid);
		Debug.Assert(metaObjectStub != null);
		obj.Initialize(implementationEditor);
		((IEditor)obj).SetObject(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
		return obj;
	}
}
