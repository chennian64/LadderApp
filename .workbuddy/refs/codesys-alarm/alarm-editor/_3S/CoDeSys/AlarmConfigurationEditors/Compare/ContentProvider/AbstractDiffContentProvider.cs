#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.ContentProvider;

internal abstract class AbstractDiffContentProvider : IDiffGenericContentProvider, IDiffGenericContentProviderBase
{
	protected readonly int _nLeftProjectHandle;

	private readonly int _nRightProjectHandle;

	protected readonly Guid _leftObjectGuid;

	private readonly Guid _rightObjectGuid;

	private IDiffGenericViewer _parentViewer;

	protected readonly IDiffGenericModificationsTable _modifications;

	public IDiffGenericViewer ParentViewer
	{
		get
		{
			return _parentViewer;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException("ContainingViewer");
			}
			_parentViewer = value;
		}
	}

	internal AbstractDiffContentProvider(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid)
	{
		_nLeftProjectHandle = nLeftProjectHandle;
		_leftObjectGuid = leftObjectGuid;
		_nRightProjectHandle = nRightProjectHandle;
		_rightObjectGuid = rightObjectGuid;
		_modifications = APEnvironment.CreateDiffModificationsTable();
	}

	protected IDiffGenericNode GetFirstNode(IDiffGenericNodePair selection)
	{
		if (selection.Left == null)
		{
			return selection.Right;
		}
		return selection.Left;
	}

	public IDiffGenericNode GetLeftTree()
	{
		return GetTree(_nLeftProjectHandle, _leftObjectGuid);
	}

	public IDiffGenericNode GetRightTree()
	{
		return GetTree(_nRightProjectHandle, _rightObjectGuid);
	}

	public virtual void Finish(bool commit)
	{
		if (!commit || !IsDirty())
		{
			return;
		}
		IMetaObject val = null;
		try
		{
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_nLeftProjectHandle, _leftObjectGuid);
			_modifications.AssignModifications(val.Object);
		}
		finally
		{
			if (val != null)
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, commit, (object)this);
			}
		}
	}

	public virtual bool CanAcceptSingle(IDiffGenericNodePair selection)
	{
		if (selection.Left == null && selection.Right == null)
		{
			return false;
		}
		GetFirstNode(selection);
		if (selection.Left == null)
		{
			IDiffGenericNode right = selection.Right;
			IDiffGenericNodeWithAttribute val = (IDiffGenericNodeWithAttribute)(object)((right is IDiffGenericNodeWithAttribute) ? right : null);
			if (val != null)
			{
				return val.HasAttribute(NodeUtilities.ATTRIBUTE_SUPPORTS_INSERT_OR_DELETE);
			}
			return false;
		}
		if (selection.Right == null)
		{
			IDiffGenericNode left = selection.Left;
			IDiffGenericNodeWithAttribute val2 = (IDiffGenericNodeWithAttribute)(object)((left is IDiffGenericNodeWithAttribute) ? left : null);
			if (val2 != null)
			{
				return val2.HasAttribute(NodeUtilities.ATTRIBUTE_SUPPORTS_INSERT_OR_DELETE);
			}
			return false;
		}
		if (selection.Left is NonEditableDiffNode)
		{
			return false;
		}
		IDiffGenericNodePair parentNode = GetParentNode(selection.Left);
		if (parentNode != null && parentNode.Left is IDiffGenericNodeWithReplacableChildren)
		{
			return true;
		}
		return NodeUtilities.GetAcceptSingleCheckerParent(selection.Left, ParentViewer, bLeftNode: true)?.CanAcceptSingle(ParentViewer, selection.Left, selection.Right) ?? true;
	}

	public bool AcceptSingle(IDiffGenericNodePair selection)
	{
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d6: Expected O, but got Unknown
		if (selection.Left == null && selection.Right == null)
		{
			return false;
		}
		if (selection.Left == null && selection.Right != null)
		{
			IDiffGenericNode right = GetParentNode(selection.Right).Right;
			IDiffGenericListNode val = (IDiffGenericListNode)(object)((right is IDiffGenericListNode) ? right : null);
			IDiffGenericNode right2 = selection.Right;
			IDiffGenericListMemberNode val2 = (IDiffGenericListMemberNode)(object)((right2 is IDiffGenericListMemberNode) ? right2 : null);
			if (val != null && val2 != null)
			{
				_modifications.AcceptInsertionToList(val, val2);
				return true;
			}
		}
		else if (selection.Left != null && selection.Right == null)
		{
			IDiffGenericNode left = GetParentNode(selection.Left).Left;
			IDiffGenericListNode val3 = (IDiffGenericListNode)(object)((left is IDiffGenericListNode) ? left : null);
			IDiffGenericNode left2 = selection.Left;
			IDiffGenericListMemberNode val4 = (IDiffGenericListMemberNode)(object)((left2 is IDiffGenericListMemberNode) ? left2 : null);
			if (val3 != null && val4 != null)
			{
				_modifications.AcceptDeletionFromList(val3, val4);
				return true;
			}
		}
		else
		{
			IDiffGenericNodePair parentNode = GetParentNode(selection.Left);
			if (parentNode != null && parentNode.Left is IDiffGenericNodeWithReplacableChildren)
			{
				IDiffGenericNodeWithReplacableChildren val5 = (IDiffGenericNodeWithReplacableChildren)parentNode.Left;
				_modifications.AcceptChildReplacements(val5, 0, parentNode.Right);
				return true;
			}
			_modifications.AcceptValueModification(selection);
		}
		return false;
	}

	public virtual bool IsDirty()
	{
		return _modifications.IsDirty();
	}

	private IDiffGenericNodePair GetParentNode(IDiffGenericNode node)
	{
		Debug.Assert(node != null, "node != null");
		Debug.Assert(ParentViewer != null, "ParentViewer != null");
		return ParentViewer.GetParentNode(node);
	}

	protected abstract IDiffGenericNode GetTree(int projectHandle, Guid objectGuid);
}
