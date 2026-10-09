using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class AbstractAction : IUndoableAction
{
	protected SFCEditor _editor;

	protected long _id;

	protected bool _bSelection;

	public long Id => _id;

	public bool UpdateSelection => _bSelection;

	public abstract string Description { get; }

	public AbstractAction(SFCEditor editor, bool bSelection)
	{
		if (editor == null)
		{
			throw new ArgumentNullException("editor");
		}
		_editor = editor;
		_id = _editor.GetImplementationObject(bToModify: false).IDVOID;
		_bSelection = bSelection;
	}

	public bool Merge(IUndoableAction action)
	{
		return false;
	}

	public object Undo()
	{
		return Undo(bUpdate: true);
	}

	public object Redo()
	{
		return Redo(bUpdate: true);
	}

	public abstract LList<long> Undo(bool bUpdate);

	public abstract LList<long> Redo(bool bUpdate);

	public virtual ISFCItem GetItem(long id, bool bWriteAccess)
	{
		ISFCImplementationObject implementationObject = _editor.GetImplementationObject(bWriteAccess);
		if (implementationObject != null)
		{
			return implementationObject.FindItem(id);
		}
		return null;
	}

	public virtual ISFCAttribute GetAttribute(long id, bool bWriteAccess)
	{
		ISFCItem item = GetItem(id, bWriteAccess);
		return (ISFCAttribute)(object)((item is ISFCAttribute) ? item : null);
	}

	public virtual ISFCElement GetElement(long id, bool bWriteAccess)
	{
		ISFCImplementationObject implementationObject = _editor.GetImplementationObject(bWriteAccess);
		if (implementationObject != null)
		{
			return implementationObject.GetElement(id);
		}
		return null;
	}
}
