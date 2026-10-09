using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class RemoveEmbeddedObjectAction : ChangeAttributeAction
{
	private IObject _obj;

	private IObjectProperty[] _objProperties;

	private int _nProjectHandle;

	private Guid _objGuid;

	private Guid _guidParent;

	private string _stName;

	public RemoveEmbeddedObjectAction(SFCEditor editor, long idAttribute, IMetaObjectStub mosObject, bool bSelection)
		: base(editor, idAttribute, "", bSelection, bSuppressFirstSelectionOnly: false)
	{
		_nProjectHandle = mosObject.ProjectHandle;
		_objGuid = mosObject.ObjectGuid;
		_guidParent = mosObject.ParentObjectGuid;
		_stName = mosObject.Name;
		IMetaObject objectToRead = APEnvironment.ObjectMgr.GetObjectToRead(mosObject.ProjectHandle, mosObject.ObjectGuid);
		_obj = objectToRead.Object;
		_objProperties = objectToRead.Properties;
	}

	public override LList<long> Undo(bool bUpdate)
	{
		if (!APEnvironment.ObjectMgr.ExistsObject(_nProjectHandle, _objGuid))
		{
			APEnvironment.ObjectMgr.AddObject(_nProjectHandle, _guidParent, _objGuid, _obj, _stName, -1);
			IMetaObject objectToModify = APEnvironment.ObjectMgr.GetObjectToModify(_nProjectHandle, _objGuid);
			try
			{
				IObjectProperty[] objProperties = _objProperties;
				foreach (IObjectProperty val in objProperties)
				{
					objectToModify.AddProperty(val);
				}
			}
			finally
			{
				if (objectToModify != null && objectToModify.IsToModify)
				{
					APEnvironment.ObjectMgr.SetObject(objectToModify, true, (object)null);
				}
			}
		}
		return base.Undo(bUpdate);
	}

	public override LList<long> Redo(bool bUpdate)
	{
		if (APEnvironment.ObjectMgr.ExistsObject(_nProjectHandle, _objGuid))
		{
			APEnvironment.ObjectMgr.RemoveObject(_nProjectHandle, _objGuid);
		}
		return base.Redo(bUpdate);
	}
}
