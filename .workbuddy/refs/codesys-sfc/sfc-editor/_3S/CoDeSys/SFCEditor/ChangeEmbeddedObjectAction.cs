using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TransitionObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class ChangeEmbeddedObjectAction : AbstractAction
{
	private int _nProjectHandle;

	private Guid _guidObjOriginal;

	private Guid _guidObjNew;

	private string _stNameOriginal;

	private string _stProposedBaseName;

	private bool _bDuplicate;

	private Guid _guidParent;

	private EmbeddedChangeMode _mode;

	public override string Description => string.Empty;

	public ChangeEmbeddedObjectAction(SFCEditor editor, IMetaObjectStub mosObject, Guid guidParent, string stProposedBaseName, bool bDuplicate, EmbeddedChangeMode mode, bool bSelection)
		: base(editor, bSelection)
	{
		_nProjectHandle = mosObject.ProjectHandle;
		_guidObjOriginal = mosObject.ObjectGuid;
		_stNameOriginal = mosObject.Name;
		_guidObjNew = Guid.Empty;
		_stProposedBaseName = stProposedBaseName;
		_guidParent = guidParent;
		_bDuplicate = bDuplicate;
		_mode = mode;
	}

	private void SetEmbeddedPropertry(Guid guidObj, bool bSet)
	{
		IMetaObject val = null;
		bool flag = false;
		try
		{
			val = APEnvironment.ObjectMgr.GetObjectToModify(_nProjectHandle, guidObj);
			if (val == null)
			{
				return;
			}
			if (val.Object is IActionObject)
			{
				IObjectProperty property = val.GetProperty(Common.GUID_ACTION_DUPLICATION_MODE_PROPERTY);
				IActionObjectDuplicationModeProperty val2 = (IActionObjectDuplicationModeProperty)(object)((property is IActionObjectDuplicationModeProperty) ? property : null);
				if (val2 == null)
				{
					val2 = APEnvironment.CreateEmbeddedActionProperty();
					val.AddProperty((IObjectProperty)(object)val2);
				}
				val2.Deep = bSet;
				flag = true;
			}
			else if (val.Object is ITransitionObject)
			{
				IObjectProperty property2 = val.GetProperty(Common.GUID_TRANSITION_DUPLICATION_MODE_PROPERTY);
				ITransitionObjectDuplicationModeProperty val3 = (ITransitionObjectDuplicationModeProperty)(object)((property2 is ITransitionObjectDuplicationModeProperty) ? property2 : null);
				if (val3 == null)
				{
					val3 = APEnvironment.CreateEmbeddedTransitionProperty();
					val.AddProperty((IObjectProperty)(object)val3);
				}
				val3.Deep = bSet;
				flag = true;
			}
		}
		finally
		{
			if (val != null)
			{
				APEnvironment.ObjectMgr.SetObject(val, flag, (object)null);
			}
		}
	}

	private void ToggleEmbedded(Guid guidObj)
	{
		IMetaObject val = null;
		bool flag = false;
		try
		{
			val = APEnvironment.ObjectMgr.GetObjectToModify(_nProjectHandle, guidObj);
			if (val == null)
			{
				return;
			}
			if (val.Object is IActionObject)
			{
				IObjectProperty property = val.GetProperty(Common.GUID_ACTION_DUPLICATION_MODE_PROPERTY);
				IActionObjectDuplicationModeProperty val2 = (IActionObjectDuplicationModeProperty)(object)((property is IActionObjectDuplicationModeProperty) ? property : null);
				if (val2 == null)
				{
					val2 = APEnvironment.CreateEmbeddedActionProperty();
					val.AddProperty((IObjectProperty)(object)val2);
				}
				val2.Deep = !val2.Deep;
				flag = true;
			}
			else if (val.Object is ITransitionObject)
			{
				IObjectProperty property2 = val.GetProperty(Common.GUID_TRANSITION_DUPLICATION_MODE_PROPERTY);
				ITransitionObjectDuplicationModeProperty val3 = (ITransitionObjectDuplicationModeProperty)(object)((property2 is ITransitionObjectDuplicationModeProperty) ? property2 : null);
				if (val3 == null)
				{
					val3 = APEnvironment.CreateEmbeddedTransitionProperty();
					val.AddProperty((IObjectProperty)(object)val3);
				}
				val3.Deep = !val3.Deep;
				flag = true;
			}
		}
		finally
		{
			if (val != null)
			{
				APEnvironment.ObjectMgr.SetObject(val, flag, (object)null);
			}
		}
	}

	public override LList<long> Undo(bool bUpdate)
	{
		if (_bDuplicate)
		{
			_ = _guidObjNew;
			if (APEnvironment.ObjectMgr.ExistsObject(_nProjectHandle, _guidObjNew))
			{
				APEnvironment.ObjectMgr.RemoveObject(_nProjectHandle, _guidObjNew);
			}
		}
		else
		{
			APEnvironment.ObjectMgr.RenameObject(_nProjectHandle, _guidObjOriginal, _stNameOriginal);
			switch (_mode)
			{
			case EmbeddedChangeMode.Set:
				SetEmbeddedPropertry(_guidObjOriginal, bSet: false);
				break;
			case EmbeddedChangeMode.Remove:
				SetEmbeddedPropertry(_guidObjOriginal, bSet: true);
				break;
			case EmbeddedChangeMode.Toggle:
				ToggleEmbedded(_guidObjOriginal);
				break;
			}
		}
		return null;
	}

	public override LList<long> Redo(bool bUpdate)
	{
		if (_bDuplicate)
		{
			IMetaObject objectToRead = APEnvironment.ObjectMgr.GetObjectToRead(_nProjectHandle, _guidObjOriginal);
			IObjectProperty[] properties = objectToRead.Properties;
			_guidObjNew = APEnvironment.ObjectMgr.AddObject(_nProjectHandle, _guidParent, Guid.NewGuid(), objectToRead.Object, _stProposedBaseName, -1);
			IMetaObject objectToModify = APEnvironment.ObjectMgr.GetObjectToModify(_nProjectHandle, _guidObjNew);
			try
			{
				IObjectProperty[] array = properties;
				foreach (IObjectProperty val in array)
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
				switch (_mode)
				{
				case EmbeddedChangeMode.Set:
					SetEmbeddedPropertry(_guidObjNew, bSet: true);
					break;
				case EmbeddedChangeMode.Remove:
					SetEmbeddedPropertry(_guidObjNew, bSet: false);
					break;
				case EmbeddedChangeMode.Toggle:
					ToggleEmbedded(_guidObjNew);
					break;
				}
			}
		}
		else
		{
			APEnvironment.ObjectMgr.RenameObject(_nProjectHandle, _guidObjOriginal, _stProposedBaseName);
			_guidObjNew = Guid.Empty;
			switch (_mode)
			{
			case EmbeddedChangeMode.Set:
				SetEmbeddedPropertry(_guidObjOriginal, bSet: true);
				break;
			case EmbeddedChangeMode.Remove:
				SetEmbeddedPropertry(_guidObjOriginal, bSet: false);
				break;
			case EmbeddedChangeMode.Toggle:
				ToggleEmbedded(_guidObjOriginal);
				break;
			}
		}
		return null;
	}
}
