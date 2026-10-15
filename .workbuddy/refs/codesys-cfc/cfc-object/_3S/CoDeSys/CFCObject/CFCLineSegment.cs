using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{1D388481-E492-4A3B-A92F-42261BCD2EAE}")]
public class CFCLineSegment : ICFCLineSegment
{
	private ICFCPoint _startPoint;

	private ICFCPoint _endPoint;

	private Orientation _orientation;

	private IEnumerable<ICFCRoutingConnection> _existingConnections;

	public ICFCPoint StartPoint
	{
		get
		{
			return _startPoint;
		}
		set
		{
			_startPoint = value;
		}
	}

	public ICFCPoint EndPoint
	{
		get
		{
			return _endPoint;
		}
		set
		{
			_endPoint = value;
		}
	}

	public Orientation Orientation
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _orientation;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_orientation = value;
		}
	}

	public IEnumerable<ICFCRoutingConnection> ExistingConnections
	{
		get
		{
			return _existingConnections;
		}
		set
		{
			_existingConnections = value;
		}
	}

	public CFCLineSegment()
	{
		_existingConnections = new LList<ICFCRoutingConnection>();
	}

	public CFCLineSegment(ICFCPoint startPoint, ICFCPoint endPoint, Orientation orientation, IEnumerable<ICFCRoutingConnection> existingConnections)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		_startPoint = startPoint;
		_endPoint = endPoint;
		_orientation = orientation;
		_existingConnections = existingConnections;
	}
}
