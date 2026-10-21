using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal interface IAcceptSingleChecker
{
	bool CanAcceptSingle(IDiffGenericViewer viewer, IDiffGenericNode nodeLeft, IDiffGenericNode nodeRight);
}
