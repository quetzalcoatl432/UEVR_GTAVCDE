#include "Utilities.h"

#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <cstring>
#include <windows.h>

uevr::API::UObject* Utilities::KismetMathLibrary = nullptr;
std::string Utilities::probeFilePath;
bool Utilities::probeEnabled = false;

void Utilities::Probe(const char* fmt, ...)
{
	if (!probeEnabled) return; // ProbeLog=false: nothing formatted or written
	static char buf[32768];
	va_list args;
	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);
	uevr::API::get()->log_error("[GTAVCDE] %s", buf);
	if (probeFilePath.empty()) return;
	FILE* f = fopen(probeFilePath.c_str(), "a");
	if (!f) return;
	time_t t = time(nullptr);
	char ts[32];
	strftime(ts, sizeof(ts), "%H:%M:%S", localtime(&t));
	fprintf(f, "[%s] %s\n", ts, buf);
	fclose(f);
}

void Utilities::InitHelperClasses()
{
	static auto kismetMathLibrary_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/Engine.KismetMathLibrary");
	if (!kismetMathLibrary_c)
	{
		uevr::API::get()->log_error("kismetMathLibrary_c not found");
		return;
	}
	KismetMathLibrary = kismetMathLibrary_c->get_class_default_object();
}

glm::fvec3 Utilities::OffsetLocalPositionFromWorld(glm::fvec3 worldPosition, glm::fvec3 forwardVector, glm::fvec3 upVector, glm::fvec3 rightVector, glm::fvec3 offsets)
{
	return worldPosition + (forwardVector * offsets.x) + (rightVector * offsets.y) + (upVector * offsets.z);
}