using _3S.CoDeSys.AutoDeclare;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterAutodeclare
{
	IAutoDeclareService CreateAutoDeclareService();

	string InvokeAutoDeclare(IAutoDeclareService service, string stContent, bool bInvokedByCommand, string stPreselectedType, string stExpression);
}
