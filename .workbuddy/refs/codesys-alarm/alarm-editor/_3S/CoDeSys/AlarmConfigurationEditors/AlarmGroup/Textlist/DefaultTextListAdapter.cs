#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;

internal sealed class DefaultTextListAdapter : ITextListAdapter
{
	private ITextListObject _textList;

	private int _iProjectHandle;

	private Guid _objectGuid;

	private string _stTextlistName;

	private IMetaObject TextListToModify
	{
		get
		{
			IMetaObject val = null;
			try
			{
				return ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(((IObject)_textList).MetaObject.ProjectHandle, ((IObject)_textList).MetaObject.ObjectGuid);
			}
			catch
			{
				throw new NonEditableTextListException();
			}
		}
	}

	public string Name => ((IObject)_textList).MetaObject.Name;

	public string TechnicalName => Name;

	public bool Available => true;

	public ITextListObject TextListObject => _textList;

	internal DefaultTextListAdapter(ITextListObject textList)
	{
		//IL_0069: Unknown result type (might be due to invalid IL or missing references)
		//IL_0073: Expected O, but got Unknown
		Debug.Assert(textList != null, "DefaultTextListAdapter needs a valid ITextListObject instance");
		_textList = textList;
		_iProjectHandle = ((IObject)_textList).MetaObject.ProjectHandle;
		_objectGuid = ((IObject)_textList).MetaObject.ObjectGuid;
		_stTextlistName = ((IObject)_textList).MetaObject.Name;
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectMgr_ObjectModified);
	}

	private void OnObjectMgr_ObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_0093: Expected O, but got Unknown
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(e.ProjectHandle, e.ObjectGuid);
		if (!typeof(ITextListObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			return;
		}
		IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(e.ProjectHandle, e.ObjectGuid);
		if (e.ProjectHandle == _iProjectHandle)
		{
			bool flag = false;
			if (!flag)
			{
				flag = _objectGuid.Equals(e.ObjectGuid);
			}
			if (!flag)
			{
				flag = _stTextlistName.Equals(objectToRead.Name);
			}
			if (flag)
			{
				_textList = (ITextListObject)objectToRead.Object;
			}
		}
	}

	private bool Find(string stID, out ITextListRow textListRow, out int iIndex)
	{
		textListRow = null;
		iIndex = 0;
		int count = _textList.Count;
		bool flag = false;
		while (!flag && iIndex < count)
		{
			textListRow = _textList.GetTextListRowAt(iIndex);
			if (stID.Equals(textListRow.ID))
			{
				flag = true;
			}
			else
			{
				iIndex++;
			}
		}
		if (!flag)
		{
			textListRow = null;
			iIndex = -1;
		}
		return flag;
	}

	public void AddId(string stID, string stText, IMetaObject textListToModify)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Expected O, but got Unknown
		Debug.Assert(textListToModify != null, "Need modifiable textlist to add an ID");
		_textList = (ITextListObject)textListToModify.Object;
		ITextListObject textList = _textList;
		ITextListObject2 val = (ITextListObject2)(object)((textList is ITextListObject2) ? textList : null);
		Debug.Assert(val != null, "DefaultTextListAdapter needs an instance of ITextListObject2");
		ITextListRow val2 = APEnvironment.CreateTextListRow();
		val2.ID = stID;
		val2.Default = stText;
		val.InsertRow(val2, 0);
	}

	public bool ContainsId(string stID)
	{
		ITextListRow textListRow = null;
		int iIndex = 0;
		return Find(stID, out textListRow, out iIndex);
	}

	public bool AddId(string stID)
	{
		bool result = false;
		if (!ContainsId(stID))
		{
			IMetaObject textListToModify = TextListToModify;
			if (textListToModify != null)
			{
				try
				{
					AddId(stID, string.Empty, textListToModify);
					result = true;
				}
				finally
				{
					((IObjectManager)APEnvironment.ObjectMgr).SetObject(textListToModify, true, (object)null);
				}
			}
		}
		return result;
	}

	public bool RemoveId(string stID)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Expected O, but got Unknown
		bool result = false;
		IMetaObject textListToModify = TextListToModify;
		if (textListToModify != null)
		{
			_textList = (ITextListObject)textListToModify.Object;
			try
			{
				ITextListRow textListRow = null;
				int iIndex = 0;
				if (Find(stID, out textListRow, out iIndex))
				{
					_textList.RemoveRow(iIndex);
					result = true;
				}
			}
			finally
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(textListToModify, true, (object)null);
			}
		}
		return result;
	}

	public bool RenameId(string stOldID, string stNewID)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Expected O, but got Unknown
		bool result = false;
		IMetaObject textListToModify = TextListToModify;
		if (textListToModify != null)
		{
			_textList = (ITextListObject)textListToModify.Object;
			try
			{
				ITextListRow textListRow = null;
				int iIndex = 0;
				if (Find(stOldID, out textListRow, out iIndex))
				{
					textListRow.ID = stNewID;
				}
			}
			finally
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(textListToModify, true, (object)null);
			}
		}
		return result;
	}

	public void SetText(string stID, string stText)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Expected O, but got Unknown
		IMetaObject textListToModify = TextListToModify;
		if (textListToModify == null)
		{
			return;
		}
		_textList = (ITextListObject)textListToModify.Object;
		try
		{
			ITextListRow textListRow = null;
			int iIndex = 0;
			if (Find(stID, out textListRow, out iIndex))
			{
				textListRow.Default = stText;
				return;
			}
			AddId(stID, stText, textListToModify);
			if (Find(stID, out textListRow, out iIndex))
			{
				textListRow.Default = stText;
			}
		}
		finally
		{
			((IObjectManager)APEnvironment.ObjectMgr).SetObject(textListToModify, true, (object)null);
		}
	}

	public ITextListRowAdapter GetText(string stID)
	{
		ITextListRow textListRow = null;
		int iIndex = 0;
		if (Find(stID, out textListRow, out iIndex))
		{
			return new DefaultTextListRowAdapter(textListRow);
		}
		return new NonExistingTextListRow(stID);
	}
}
