using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.ContentProvider;

[TypeGuid("{C4E325A6-D497-4B80-9E70-BBF0AB58B06B}")]
internal sealed class FileLimitDiffContentProvider : IDiffGenericSnippetProvider, IDiffGenericContentProviderBase
{
	private IDiffGenericContentProviderBase _parent;

	private readonly IDiffGenericModificationsTable _modifications;

	public IDiffGenericContentProviderBase Parent
	{
		get
		{
			return _parent;
		}
		set
		{
			_parent = value;
		}
	}

	public FileLimitDiffContentProvider()
	{
		_modifications = APEnvironment.CreateDiffModificationsTable();
	}

	private Icon GetIcon(string stIconName)
	{
		return APEnvironment.Engine.ResourceManager.GetIcon(GetType(), $"_3S.CoDeSys.VisualElem.Resources.{stIconName}.ico");
	}

	public IDiffGenericNode GetTree(IObject obj, IDiffGenericSnippetContext ctx)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		IFileLimit fileLimit = ((IFileLimitDiffGenericSnippetContext)ctx).FileLimit;
		FileLimitRootDiffNode fileLimitRootDiffNode = new FileLimitRootDiffNode((IDiffGenericContentProviderBase)(object)this, fileLimit);
		TreeBuilderFactory.Instance.CreateInstance(fileLimit)?.AddChildNodes(fileLimitRootDiffNode, null, (IDiffGenericContentProviderBase)(object)this);
		return (IDiffGenericNode)(object)fileLimitRootDiffNode;
	}

	public void Finish(IObject obj, bool commit)
	{
		if (commit && IsDirty())
		{
			_modifications.AssignModifications(obj);
		}
	}

	public bool CanAcceptSingle(IDiffGenericNodePair selection)
	{
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		if (selection.Left == null || selection.Right == null)
		{
			return false;
		}
		if (selection.Left is IDiffGenericNodeWithAttribute && ((IDiffGenericNodeWithAttribute)selection.Left).HasAttribute(NodeUtilities.ATTRIBUTE_FILE_LIMIT_ROOT_NODE))
		{
			return true;
		}
		if (selection.Left is IDiffGenericNodeWithSimpleValue)
		{
			return selection.Right is IDiffGenericNodeWithSimpleValue;
		}
		return false;
	}

	public bool AcceptSingle(IDiffGenericNodePair selection)
	{
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Expected O, but got Unknown
		if (selection.Left == null || selection.Right == null)
		{
			return false;
		}
		IDiffGenericContentProviderBase parent = _parent;
		IDiffGenericContentProvider val = (IDiffGenericContentProvider)(object)((parent is IDiffGenericContentProvider) ? parent : null);
		if (val != null)
		{
			IDiffGenericNodePair parentNode = val.ParentViewer.GetParentNode(selection.Left);
			if (parentNode != null && parentNode.Left is IDiffGenericNodeWithReplacableChildren)
			{
				IDiffGenericNodeWithReplacableChildren val2 = (IDiffGenericNodeWithReplacableChildren)parentNode.Left;
				_modifications.AcceptChildReplacements(val2, 0, parentNode.Right);
				return true;
			}
		}
		_modifications.AcceptValueModification(selection);
		return false;
	}

	public bool IsDirty()
	{
		return _modifications.IsDirty();
	}
}
