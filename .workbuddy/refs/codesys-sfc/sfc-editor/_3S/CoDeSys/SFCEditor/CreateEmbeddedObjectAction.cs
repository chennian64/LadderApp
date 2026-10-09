using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class CreateEmbeddedObjectAction : ChangeAttributeAction
{
	private IObject _obj;

	private IList<IObjectProperty> _objProperties;

	private int _nProjectHandle;

	private Guid _guidParent;

	private string _stName;

	private Guid _guidNewEmbeddedObject;

	public CreateEmbeddedObjectAction(SFCEditor editor, int nProjectHandle, Guid guidParent, IObject obj, IList<IObjectProperty> objProps, string stName, bool bSelection)
		: base(editor, -1L, "", bSelection, bSuppressFirstSelectionOnly: false)
	{
		_nProjectHandle = nProjectHandle;
		_guidParent = guidParent;
		_stName = stName;
		_obj = obj;
		_objProperties = objProps;
	}

	public override LList<long> Undo(bool bUpdate)
	{
		if (APEnvironment.ObjectMgr.ExistsObject(_nProjectHandle, _guidNewEmbeddedObject))
		{
			APEnvironment.ObjectMgr.RemoveObject(_nProjectHandle, _guidNewEmbeddedObject);
		}
		return base.Redo(bUpdate);
	}

	public override LList<long> Redo(bool bUpdate)
	{
		_guidNewEmbeddedObject = APEnvironment.ObjectMgr.AddObject(_nProjectHandle, _guidParent, Guid.NewGuid(), _obj, _stName, -1);
		if (_objProperties != null)
		{
			IMetaObject objectToModify = APEnvironment.ObjectMgr.GetObjectToModify(_nProjectHandle, _guidNewEmbeddedObject);
			try
			{
				foreach (IObjectProperty objProperty in _objProperties)
				{
					objectToModify.AddProperty(objProperty);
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
}
