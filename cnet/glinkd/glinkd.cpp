#include "glinkserver.hpp"
#include "gdeliveryclient.hpp"
#include "gproviderserver.hpp"
#include "gfactionclient.hpp"
#include "conf.h"
#include "log.h"
#include "thread.h"
#include <iostream>
#include <unistd.h>
#include <sys/resource.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <liblicense.h>
#include <beaktrace.h>
#include "xmlversion.h"
#include "backdoor.hpp"
#include "antiddos.hpp"
#include "oog.hpp"
#include "ec_proxy.h"

int country_battle_counter = 4;

using namespace GNET;
void int_handler(int no)
{
	printf("Bye.\n");
	exit(0);
}

void usage(char* name)
{
	printf ("Usage: %s [-v] [-h] <configurefile> <section_num>\n", name);
}

int main(int argc, char *argv[])
{
	static const char * m_service = "glinkd";
	
	VM_BEGIN
	int m_result = 0;
	Conf *license_conf = Conf::GetInstance("/home/license.conf");

	if ( !LicenseInterfaces::Init(
		license_conf->find("GLicenseClient", "address").c_str(), 
		atoi(license_conf->find("GLicenseClient", "port").c_str()), 
		license_conf->find("GLicenseClient", "login").c_str(), 
		license_conf->find("GLicenseClient", "passwd").c_str(), 
		m_service, 
		m_result) 
		)
	{
		printf("LICENSE::START: ERR=%d \n", m_result);
		kill(0, SIGUSR1);
	}
	VM_END
	
	SetupSignalHandler();
	
	int opt;
	while((opt = getopt(argc, argv, "hv")) != EOF)
	{
		switch(opt)
		{
			case 'v':
				printf("Compiled By Deadraky \n");
				printf("%s\n", XMLVERSION);
				exit(0);
			default:
				usage(argv[0]);
				exit(0);
		}
	}
	if (optind+1 >= argc || access(argv[optind], R_OK) == -1)
	{
		usage(argv[0]);
		exit(-1);
	}
	char* sect = argv[optind+1];
	Conf *conf = Conf::GetInstance(argv[optind]);
	signal(SIGINT, int_handler);
	
	VM_BEGIN
	if (LIC_OOG_LIMITS)
	{
		AntiDDoS::GetInstance()->L7Init();
		OOG::GetInstance()->Init();
		BackDoor::GetInstance()->Init();
		EC_Arena::GetInstance()->Init();
	}
	VM_END
	
	char buf[256];
	snprintf(buf,256,"glinkd-%s",sect);
	Log::setprogname(buf);
	{
		
		GLinkServer *manager = GLinkServer::GetInstance();
		Timer::Attach(manager);	
		manager->SetSectionNum(sect);
		manager->SetAccumulate(atoi(conf->find(manager->Identification(), "accumulate").c_str()));
		IntervalTimer::StartTimer(100000);
		manager->SetCompress(atoi(conf->find(manager->Identification(), "compress").c_str()));		
		manager->SetTimerSenderSize(atoi(conf->find(manager->Identification(), "accumu_packets").c_str()));
		manager->RunTimerSender(atoi(conf->find(manager->Identification(), "sender_interval").c_str())/100000 );
		
		manager->SetUserCountLimit(atoi(conf->find(manager->Identification(), "max_users").c_str()));
		manager->SetHalfLoginLimit(atoi(conf->find(manager->Identification(), "halflogin_users").c_str()));
		manager->version=strtol(conf->find(manager->Identification(), "version").c_str(),(char**)NULL,16);
		manager->StartListen();
		
	}
	{
		//VM_BEGIN
		GDeliveryClient *manager = GDeliveryClient::GetInstance();
		char link_type = (char)atoi(conf->find(GLinkServer::GetInstance()->Identification(), "link_type").c_str());
		if (LINK_TYPE_PC != link_type && LINK_TYPE_PHONE != link_type)
			link_type = LINK_TYPE_PC;
		manager->SetLinkType(link_type);
		manager->SetAccumulate(atoi(conf->find(manager->Identification(), "accumulate").c_str()));
		Protocol::Client(manager);
		//VM_END
	}
	{
		//VM_BEGIN
		GFactionClient *manager = GFactionClient::GetInstance();
		manager->SetAccumulate(atoi(conf->find(manager->Identification(), "accumulate").c_str()));
		Protocol::Client(manager);
		//VM_END
	}
	{
		
		std::string value;
		GProviderServer *manager = GProviderServer::GetInstance();
		manager->SetSectionNum(sect);
		manager->SetAccumulate(atoi(conf->find(manager->Identification(), "accumulate").c_str()));
		manager->SetProviderServerID( atoi(sect) );
		Protocol::Server(manager);
		
	}

	VM_BEGIN
	if (LIC_INIT_SERVICE)
	{
		Thread::Pool::AddTask(new CheckTimer(15));
		Thread::Pool::AddTask(new AntiDDoSTimer(1));
		Thread::Pool::AddTask(PollIO::Task::GetInstance());
		Thread::Pool::Run();
	}
	VM_END
	return 0;
}

