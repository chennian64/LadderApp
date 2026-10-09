using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class BranchHelper
{
	private IDictionary<long, bool> _dictBoxConnectedToSourceDemuxMayBeIndirect = new LDictionary<long, bool>();

	internal void Clear()
	{
		_dictBoxConnectedToSourceDemuxMayBeIndirect.Clear();
	}

	internal bool ConnectedToSourceDemuxMayBeIndirect(long nBoxId)
	{
		bool value = false;
		_dictBoxConnectedToSourceDemuxMayBeIndirect.TryGetValue(nBoxId, out value);
		return value;
	}

	internal void SetConnectedToSourceDemuxMayBeIndirect(long nBoxId, bool bBoxConnectedToSourceDemuxMayBeIndirect)
	{
		bool value = false;
		if (_dictBoxConnectedToSourceDemuxMayBeIndirect.TryGetValue(nBoxId, out value))
		{
			value = value || bBoxConnectedToSourceDemuxMayBeIndirect;
			_dictBoxConnectedToSourceDemuxMayBeIndirect[nBoxId] = value;
		}
		else
		{
			_dictBoxConnectedToSourceDemuxMayBeIndirect.Add(nBoxId, bBoxConnectedToSourceDemuxMayBeIndirect);
		}
	}
}
