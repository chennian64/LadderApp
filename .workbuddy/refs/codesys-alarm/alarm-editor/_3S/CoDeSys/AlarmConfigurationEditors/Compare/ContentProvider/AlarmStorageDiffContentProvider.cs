using System;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.SnippetContext;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.ContentProvider;

internal sealed class AlarmStorageDiffContentProvider : AbstractDiffContentProvider, IFileLimitDiffGenericContentProvider, IDiffGenericContentProviderBase
{
	private IDiffGenericSnippetProvider _fileLimitSnippetProvider;

	internal AlarmStorageDiffContentProvider(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid)
		: base(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid)
	{
		_fileLimitSnippetProvider = (IDiffGenericSnippetProvider)(object)new FileLimitDiffContentProvider();
	}

	public override void Finish(bool commit)
	{
		if (!commit || !IsDirty())
		{
			return;
		}
		IMetaObject val = null;
		try
		{
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_nLeftProjectHandle, _leftObjectGuid);
			_fileLimitSnippetProvider.Finish(val.Object, commit);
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

	public override bool IsDirty()
	{
		if (!_modifications.IsDirty())
		{
			return ((IDiffGenericContentProviderBase)_fileLimitSnippetProvider).IsDirty();
		}
		return true;
	}

	protected override IDiffGenericNode GetTree(int projectHandle, Guid objectGuid)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Expected O, but got Unknown
		IDatabaseFileAlarmStorageObject val = (IDatabaseFileAlarmStorageObject)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(projectHandle, objectGuid).Object;
		InvisibleRootDiffNode invisibleRootDiffNode = new InvisibleRootDiffNode();
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareSubdirectory_Text, null);
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		EditableDiffNode node = new EditableDiffNode(((IDatabaseFileRuntimeStorage)val).SubDirectory, ConfigurationEntry.Subdirectory);
		titledDiffNode.AddChild((IDiffGenericNode)(object)node);
		FileLimitDiffGenericSnippetContext fileLimitDiffGenericSnippetContext = new FileLimitDiffGenericSnippetContext
		{
			FileLimit = ((IDatabaseFileRuntimeStorage)val).FileLimit,
			ParentViewer = base.ParentViewer
		};
		_fileLimitSnippetProvider.Parent = (IDiffGenericContentProviderBase)(object)this;
		invisibleRootDiffNode.AddChild(_fileLimitSnippetProvider.GetTree((IObject)(object)val, (IDiffGenericSnippetContext)(object)fileLimitDiffGenericSnippetContext));
		return (IDiffGenericNode)(object)invisibleRootDiffNode;
	}

	public IFileLimit GetFileLimit(IObject modifiableObject)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		return ((IDatabaseFileRuntimeStorage)(IDatabaseFileAlarmStorageObject)modifiableObject).FileLimit;
	}

	public void SetFileLimit(IObject modifiableObject, IFileLimit fileLimit)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		((IDatabaseFileRuntimeStorage)(IDatabaseFileAlarmStorageObject)modifiableObject).FileLimit = fileLimit;
	}
}
