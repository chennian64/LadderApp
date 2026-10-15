using System;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

public class CFCConnectedEventArgs : EventArgs
{
	private ICFCPin _sourcePin;

	private ICFCPin _destinationPin;

	public ICFCPin SourcePin => _sourcePin;

	public ICFCPin DestinationPin => _destinationPin;

	public CFCConnectedEventArgs(ICFCPin sourcePin, ICFCPin destinationPin)
	{
		_sourcePin = sourcePin;
		_destinationPin = destinationPin;
	}
}
