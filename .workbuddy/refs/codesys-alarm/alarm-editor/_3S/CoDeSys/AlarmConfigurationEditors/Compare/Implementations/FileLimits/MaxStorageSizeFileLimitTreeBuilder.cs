using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.FileLimits;

internal sealed class MaxStorageSizeFileLimitTreeBuilder : ITreeBuilder
{
	private IStorageSizeLimit _storageSizeLimit;

	internal MaxStorageSizeFileLimitTreeBuilder(IFileLimit fileLimit)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_storageSizeLimit = (IStorageSizeLimit)fileLimit;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		//IL_006b: Unknown result type (might be due to invalid IL or missing references)
		TitledDiffNodeWithProvider titledDiffNodeWithProvider = new TitledDiffNodeWithProvider(provider, Strings.CompareFileLimitMaxStorageSize_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNodeWithProvider);
		titledDiffNodeWithProvider.AddAttribute(NodeUtilities.ATTRIBUTE_FILE_LIMIT_ROOT_NODE);
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareSize_Text, null);
		titledDiffNodeWithProvider.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new FileLimitEditableDiffNodeWithProvider(provider, _storageSizeLimit.Size, ConfigurationEntry.MaxFileSize));
		titledDiffNode = new TitledDiffNode(Strings.CompareUnit_Text, null);
		titledDiffNodeWithProvider.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new FileLimitEditableDiffNodeWithProvider(provider, _storageSizeLimit.Unit, ConfigurationEntry.MaxFileSizeUnit));
	}
}
