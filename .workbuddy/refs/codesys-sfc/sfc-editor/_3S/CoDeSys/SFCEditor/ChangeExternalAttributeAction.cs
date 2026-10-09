#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class ChangeExternalAttributeAction : ChangeAttributeAction
{
	private IMetaObjectStub _mosOwnerObject;

	private long _idAttribute = -1L;

	public ChangeExternalAttributeAction(SFCEditor editor, long idAttribute, IMetaObjectStub mosOwnerObject, string stText, bool bSelection)
		: base(editor, idAttribute, stText, bSelection, bSuppressFirstSelectionOnly: false)
	{
		_mosOwnerObject = mosOwnerObject;
		_idAttribute = idAttribute;
		_stText = stText;
		IMetaObject objectToRead = APEnvironment.ObjectMgr.GetObjectToRead(mosOwnerObject.ProjectHandle, mosOwnerObject.ObjectGuid);
		Debug.Assert(objectToRead != null);
		ISFCAttribute attribute = GetAttribute(objectToRead, _idAttribute);
		if (attribute != null)
		{
			_stOldText = attribute.Value.Value;
		}
	}

	private ISFCAttribute GetAttribute(IMetaObject meta, long id)
	{
		ISFCImplementationObject sFCImplementationObject = new SFCActionImplementationObjectProvider().GetSFCImplementationObject(meta.Object);
		if (sFCImplementationObject != null)
		{
			ISFCItem obj = sFCImplementationObject.FindItem(id);
			return (ISFCAttribute)(object)((obj is ISFCAttribute) ? obj : null);
		}
		return null;
	}

	public override LList<long> Undo(bool bUpdate)
	{
		IMetaObject val = null;
		try
		{
			val = APEnvironment.ObjectMgr.GetObjectToModify(_mosOwnerObject.ProjectHandle, _mosOwnerObject.ObjectGuid);
			Debug.Assert(val != null);
			ISFCAttribute attribute = GetAttribute(val, _idAttribute);
			if (attribute != null)
			{
				SetValue(attribute, _stOldText);
			}
		}
		catch
		{
		}
		finally
		{
			if (val != null)
			{
				APEnvironment.ObjectMgr.SetObject(val, true, (object)null);
			}
		}
		return new LList<long>();
	}

	public override LList<long> Redo(bool bUpdate)
	{
		IMetaObject val = null;
		try
		{
			val = APEnvironment.ObjectMgr.GetObjectToModify(_mosOwnerObject.ProjectHandle, _mosOwnerObject.ObjectGuid);
			Debug.Assert(val != null);
			ISFCAttribute attribute = GetAttribute(val, _idAttribute);
			if (attribute != null)
			{
				SetValue(attribute, _stText);
			}
		}
		catch
		{
		}
		finally
		{
			if (val != null)
			{
				APEnvironment.ObjectMgr.SetObject(val, true, (object)null);
			}
		}
		return new LList<long>();
	}
}
