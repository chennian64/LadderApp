using System;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractRoutingAction : AbstractAction
{
	protected ICFCRoutingImplementationObject _impl;

	protected ICFCConnectionPathTable _connectionTable;

	public AbstractRoutingAction(IHost host, ICFCRoutingImplementationObject implementationObject)
		: base(host)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Expected O, but got Unknown
		if (implementationObject == null)
		{
			throw new ArgumentNullException("implementation object");
		}
		_impl = implementationObject;
		_connectionTable = (ICFCConnectionPathTable)((ICloneable)implementationObject.RoutingPaths).Clone();
	}

	public override object Undo()
	{
		ICFCImplementationObject reducedImplementationObject = _host.GetReducedImplementationObject(includePage: false);
		ICFCRoutingImplementationObject val = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
		if (val != null)
		{
			val.RoutingPaths = _connectionTable;
		}
		return null;
	}
}
