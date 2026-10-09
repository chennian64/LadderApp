using System;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class BranchInformation : IHasOnlineValue
{
	private int _nSource;

	private LList<int> _destinations = new LList<int>();

	private INWLOnlineValue _online;

	public int Source
	{
		get
		{
			return _nSource;
		}
		set
		{
			_nSource = value;
		}
	}

	public int[] Destinations => _destinations.ToArray();

	public INWLOnlineValue Online
	{
		get
		{
			return _online;
		}
		set
		{
			_online = value;
		}
	}

	public void AddDestination(int nNetwork)
	{
		if (_destinations.Contains(nNetwork))
		{
			throw new ArgumentException("Network is already in the destinations list");
		}
		_destinations.Add(nNetwork);
	}

	public void AddDestinationNoCheck(int nNetwork)
	{
		_destinations.Add(nNetwork);
	}
}
