using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;

internal interface ITreeBuilder
{
	void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider);
}
