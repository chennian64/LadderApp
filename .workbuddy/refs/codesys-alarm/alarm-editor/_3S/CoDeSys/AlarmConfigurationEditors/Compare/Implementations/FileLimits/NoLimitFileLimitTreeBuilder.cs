using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.FileLimits;

internal sealed class NoLimitFileLimitTreeBuilder : ITreeBuilder
{
	internal NoLimitFileLimitTreeBuilder(IFileLimit fileLimit)
	{
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		TitledDiffNodeWithProvider titledDiffNodeWithProvider = new TitledDiffNodeWithProvider(provider, Strings.CompareFileLimitNoLimit_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNodeWithProvider);
		titledDiffNodeWithProvider.AddAttribute(NodeUtilities.ATTRIBUTE_FILE_LIMIT_ROOT_NODE);
	}
}
