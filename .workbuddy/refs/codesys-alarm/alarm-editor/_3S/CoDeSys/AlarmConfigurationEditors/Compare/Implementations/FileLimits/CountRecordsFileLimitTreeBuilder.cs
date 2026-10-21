using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.FileLimits;

internal sealed class CountRecordsFileLimitTreeBuilder : ITreeBuilder
{
	private ICountRecordsLimit _countRecordsLimit;

	internal CountRecordsFileLimitTreeBuilder(IFileLimit fileLimit)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_countRecordsLimit = (ICountRecordsLimit)fileLimit;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		TitledDiffNodeWithProvider titledDiffNodeWithProvider = new TitledDiffNodeWithProvider(provider, Strings.CompareFileLimitCountRecords_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNodeWithProvider);
		titledDiffNodeWithProvider.AddAttribute(NodeUtilities.ATTRIBUTE_FILE_LIMIT_ROOT_NODE);
		titledDiffNodeWithProvider.AddChild((IDiffGenericNode)(object)new FileLimitEditableDiffNodeWithProvider(provider, _countRecordsLimit.CountRecords, ConfigurationEntry.MaxRowCount));
	}
}
